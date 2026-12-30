"""Local C13 service for synthetic profiles. Player identity always comes from a session."""
import hashlib
import hmac
import re
import secrets
import sqlite3
import threading
import time
from collections import Counter

VERSION = "0.1.13"
APPLICATION_ID = 0x50464331  # "PFC1", independent from game saves
SESSION_TTL, INVITE_TTL, PIN_WINDOW = 1800, 120, 60
HANDOFF_TTL, MISSION_TTL, PENALTY_TTL = 30, 7200, 180
SERVER_KEY = re.compile("[0-9a-fA-F]{64}")
MISSION_ID = re.compile("[0-9a-f]{32}")
PIN = re.compile("[0-9]{3}")
TOKEN = re.compile("[A-Za-z0-9_-]{43}")
BASE = """
CREATE TABLE accounts(id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL,
    folded TEXT UNIQUE NOT NULL, recovery BLOB UNIQUE NOT NULL);
"""
SOCIAL = """
CREATE TABLE links(sender INTEGER REFERENCES accounts ON DELETE CASCADE,
    target INTEGER REFERENCES accounts ON DELETE CASCADE, PRIMARY KEY(sender,target),
    CHECK (sender<>target));
CREATE TABLE guilds(id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, folded TEXT NOT NULL UNIQUE,
    owner INTEGER UNIQUE REFERENCES accounts ON DELETE CASCADE);
CREATE TABLE members(user INTEGER PRIMARY KEY REFERENCES accounts ON DELETE CASCADE,
    guild INTEGER REFERENCES guilds ON DELETE CASCADE);
"""
OUTCOMES = """
CREATE TABLE outcomes(mission TEXT PRIMARY KEY, room INTEGER NOT NULL, map INTEGER NOT NULL,
    won INTEGER NOT NULL, receipt BLOB NOT NULL, rewards INTEGER NOT NULL);
CREATE TABLE results(mission TEXT REFERENCES outcomes ON DELETE CASCADE,
    user INTEGER REFERENCES accounts ON DELETE CASCADE, reward INTEGER NOT NULL, PRIMARY KEY(mission,user));
CREATE INDEX results_by_user ON results(user);
"""
LIVE = """
ALTER TABLE outcomes ADD COLUMN claim BLOB;
CREATE UNIQUE INDEX outcome_claim ON outcomes(claim);
CREATE TABLE runtime(id INTEGER PRIMARY KEY CHECK(id=1), verifier BLOB NOT NULL);

CREATE TABLE sessions(user INTEGER PRIMARY KEY, digest BLOB UNIQUE, expires INTEGER);
CREATE TABLE offers(target INTEGER, guild INTEGER, expires INTEGER, PRIMARY KEY(target,guild));
CREATE TABLE rooms(id INTEGER PRIMARY KEY AUTOINCREMENT, host INTEGER UNIQUE, map INTEGER, lock BLOB);
CREATE TABLE seats(seq INTEGER PRIMARY KEY AUTOINCREMENT, room INTEGER, user INTEGER UNIQUE, role INTEGER,
    ready INTEGER NOT NULL DEFAULT 0);
CREATE TABLE invites(target INTEGER, room INTEGER, expires INTEGER, PRIMARY KEY(target,room));
CREATE TABLE kicks(target INTEGER, room INTEGER, PRIMARY KEY(target,room));
CREATE TABLE strikes(user INTEGER, room INTEGER, expires INTEGER);
CREATE TABLE missions(mission BLOB PRIMARY KEY, nonce BLOB UNIQUE NOT NULL, claim BLOB UNIQUE,
    room INTEGER UNIQUE, map INTEGER, host INTEGER, expires REAL NOT NULL, running INTEGER NOT NULL DEFAULT 0);
CREATE TABLE roster(mission BLOB REFERENCES missions ON DELETE CASCADE, seq INTEGER,
    user INTEGER, role INTEGER, ticket BLOB UNIQUE, forfeited INTEGER NOT NULL DEFAULT 0, PRIMARY KEY(mission,user));
CREATE UNIQUE INDEX one_active_mission ON roster(user) WHERE ticket IS NOT NULL;
CREATE TABLE penalties(user INTEGER PRIMARY KEY, expires REAL NOT NULL);
"""
# Additive extension to v4. Keep the existing UE catalogue and PvE protocol
# compatible, including already-issued sessions and unfinished PvE missions.
PVP = """
CREATE TABLE IF NOT EXISTS pvp_parties(
    room INTEGER PRIMARY KEY REFERENCES rooms(id) ON DELETE CASCADE,
    size INTEGER NOT NULL CHECK(size IN (1,3,5)),
    mode INTEGER NOT NULL CHECK(mode BETWEEN 0 AND 4),
    epoch INTEGER NOT NULL DEFAULT 0, last_map INTEGER, rival INTEGER);
CREATE TABLE IF NOT EXISTS pvp_queue(
    seq INTEGER PRIMARY KEY AUTOINCREMENT,
    room INTEGER NOT NULL UNIQUE REFERENCES pvp_parties ON DELETE CASCADE, since REAL NOT NULL);
CREATE TABLE IF NOT EXISTS pvp_runs(
    mission BLOB PRIMARY KEY REFERENCES missions ON DELETE CASCADE,
    blue INTEGER NOT NULL, red INTEGER NOT NULL, size INTEGER NOT NULL, mode INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS pvp_outcomes(
    mission TEXT PRIMARY KEY REFERENCES outcomes ON DELETE CASCADE,
    winner INTEGER NOT NULL, size INTEGER NOT NULL, mode INTEGER NOT NULL);
CREATE TABLE IF NOT EXISTS pvp_sides(
    mission TEXT, user INTEGER, team INTEGER NOT NULL, PRIMARY KEY(mission,user),
    FOREIGN KEY(mission,user) REFERENCES results(mission,user) ON DELETE CASCADE);
"""
REMATCH_DELAY = 8
PVP_TABLES = ("pvp_queue", "pvp_parties", "pvp_runs", "pvp_sides", "pvp_outcomes")
RUNTIME_TABLES = ("roster", "missions", "penalties", "seats", "rooms", "sessions", "kicks", "strikes", "offers", "invites")


def migrate(db, target=4):
    """Atomic and reversible. Refuse rollback if it would discard data."""
    try:
        db.execute("BEGIN IMMEDIATE")
        current = db.execute("PRAGMA user_version").fetchone()[0]
        app = db.execute("PRAGMA application_id").fetchone()[0]
        if current not in range(5) or target not in range(1, 5):
            raise ValueError("Unsupported C13 schema")
        if not current:
            if app or db.execute("SELECT 1 FROM sqlite_schema WHERE name NOT LIKE 'sqlite_%'").fetchone():
                raise ValueError("Nonempty unversioned database")
            db.execute(f"PRAGMA application_id={APPLICATION_ID}")
        elif app != APPLICATION_ID:
            raise ValueError("Foreign database")
        if target == 4 and current == 4:
            # Upgrade a database created before PvP without touching live data.
            for statement in PVP.split(";"):
                if statement.strip():
                    db.execute(statement)
        if current >= 4 and target < 4:
            for table in PVP_TABLES:
                if db.execute("SELECT 1 FROM sqlite_schema WHERE name=?", (table,)).fetchone():
                    if db.execute(f"SELECT 1 FROM {table} LIMIT 1").fetchone():
                        raise ValueError("PvP records present, rollback refused")
                    db.execute("DROP TABLE " + table)
            if (any(db.execute(f"SELECT 1 FROM {t} LIMIT 1").fetchone() for t in RUNTIME_TABLES)
                    or db.execute("SELECT 1 FROM outcomes WHERE claim IS NOT NULL LIMIT 1").fetchone()):
                raise ValueError("Recovery data present, rollback refused")
            for table in (*RUNTIME_TABLES, "runtime"):
                db.execute("DROP TABLE " + table)
            db.execute("DROP INDEX outcome_claim")
            db.execute("ALTER TABLE outcomes DROP COLUMN claim")
        if current >= 3 and target < 3:
            if db.execute("SELECT 1 FROM outcomes LIMIT 1").fetchone():
                raise ValueError("Mission results present, rollback refused")
            db.execute("DROP TABLE results")
            db.execute("DROP TABLE outcomes")
        if current >= 2 and target == 1:
            if db.execute("SELECT EXISTS(SELECT 1 FROM links UNION ALL SELECT 1 FROM guilds)").fetchone()[0]:
                raise ValueError("Social data present, rollback refused")
            for table in ("members", "guilds", "links"):
                db.execute("DROP TABLE " + table)
        for version, sql in enumerate((BASE, SOCIAL, OUTCOMES, LIVE + PVP), 1):
            if current < version <= target:
                for statement in sql.split(";"):
                    if statement.strip():
                        db.execute(statement)
        db.execute(f"PRAGMA user_version={target}")
        db.commit()
    except Exception:
        db.rollback()
        raise


def digest(secret):
    return hashlib.sha256(secret.encode("ascii")).digest()


class Rejected(Exception):
    def __init__(self, status, code):
        self.status, self.code = status, code


def check(ok, code, status=400):
    if not ok:
        raise Rejected(status, code)


def callsign(name):
    check(type(name) is str and 3 <= len(name) <= 20
          and all(ch.isalpha() or ch.isdecimal() for ch in name)
          and len(name.encode("utf-16-le")) <= 40, "name")
    return "".join(ch.lower()[0] for ch in name)


def number(n, what, low, high):
    check(type(n) is int and low <= n <= high, what)
    return n


FIELDS = {
    "register": ("name", "version"), "login": ("key", "version"), "logout": (), "delete": ("key",),
    "friend": ("name",), "unfriend": ("name",), "contacts": (),
    "guild": ("name",), "guild-offer": ("name",), "guild-accept": ("guild",), "guild-leave": (),
    "create": ("pin", "map", "role"), "list": (), "join": ("lobby", "pin", "role"),
    "invite": ("name", "via"), "leave": (), "kick": ("name",), "choose": ("role",), "room": (),
    "ready": ("lobby", "ready"), "start": ("lobby",), "current": (),
    "ticket": ("mission",), "result": ("mission",),
    "handoff": ("mission", "lobby", "claim"), "release": ("mission", "lobby", "id", "claim"),
    "forfeit": ("mission", "lobby", "id", "claim"),
    "finish": ("mission", "lobby", "won", "eligible", "claim"),
    "pvp-create": ("size", "mode", "role"), "pvp-state": (),
    "pvp-mode": ("lobby", "epoch", "mode"), "pvp-ready": ("lobby", "epoch", "ready"),
    "pvp-continue": ("lobby", "epoch"), "pvp-finish": ("mission", "lobby", "winner", "claim"),
}


class Directory:
    def __init__(self, path=":memory:", clock=None, *, server_key=None):
        if server_key is not None and not SERVER_KEY.fullmatch(server_key):
            raise ValueError("Invalid C13 server key")
        self.server_digest = digest(server_key) if server_key else None
        self.guard = threading.Lock()
        self.counters = Counter()
        # A monotonic timestamp from the previous boot cannot represent downtime.
        self.clock = clock or (time.monotonic if path == ":memory:" else time.time)
        secret = server_key.encode("ascii") if server_key else secrets.token_bytes(32)
        self.salt = hmac.digest(secret, b"frontier/c13/pin", "sha256")
        self.run_key = hmac.digest(secret, b"frontier/c13/run", "sha256")
        self.db = sqlite3.connect(path, check_same_thread=False)
        self.sql = self.db.execute
        try:
            self.sql("PRAGMA foreign_keys=ON")
            self.sql("PRAGMA secure_delete=ON")
            self.sql("PRAGMA temp_store=MEMORY")
            self.sql("PRAGMA locking_mode=EXCLUSIVE")
            self.sql("PRAGMA synchronous=FULL")
            migrate(self.db)
            with self.db:
                self.attach(secret if server_key else None)
        except Exception:
            self.db.close()
            raise

    def attach(self, secret):
        # Without a server secret, the standalone lobby remains temporary.
        verifier = hmac.digest(secret, b"frontier/c13/owner", "sha256") if secret else None
        owner = self.one("SELECT verifier FROM runtime")
        if owner and verifier and hmac.compare_digest(owner, verifier):
            self.prune()
            return
        if owner:
            # Prune expired records, but roll this transaction back too if the
            # old service still owns any protected, unexpired state.
            self.prune()
            if any(self.one(f"SELECT 1 FROM {t} LIMIT 1") for t in ("missions", "rooms", "penalties")):
                raise ValueError("Restart with the original C13 server key")
        # Key rotation is allowed only with no open matches, rooms or penalties.
        # Old tokens must never work after rotation. Accounts and receipts survive.
        for table in RUNTIME_TABLES:
            self.sql(f"DELETE FROM {table}")
        self.sql("DELETE FROM runtime")
        if verifier:
            self.sql("INSERT INTO runtime VALUES(1,?)", (verifier,))

    def issue(self, purpose, nonce):
        # Store only the random nonce and lookup hashes. Derive the same public
        # assignment and personal tickets again in the replacement process.
        return hmac.digest(self.run_key, purpose.encode("ascii") + b":" + nonce, "sha256")[:16].hex()

    def restore_ticket(self, user, nonce, stored):
        ticket = self.issue(f"ticket:{user}", nonce)
        check(hmac.compare_digest(stored, digest(ticket)), "recovery", 503)
        return ticket

    def close(self):
        self.db.close()

    def one(self, query, *args):
        row = self.sql(query, args).fetchone()
        return row[0] if row else None

    def request(self, route, data, token=""):
        # One transaction protects both the final seat and the failed-attempt budget.
        with self.guard:
            with self.db:
                self.prune()
            try:
                with self.db:
                    response = self.dispatch(route, data, token)
            except Rejected as e:
                self.counters[e.code] += 1
                return e.status, {"error": e.code}
            self.counters["ok"] += 1
            return 200, response

    def prune(self):
        now = self.clock()
        self.sql("DELETE FROM missions WHERE expires<=?", (now,))
        for user, in self.sql("SELECT user FROM sessions WHERE expires<=?", (now,)).fetchall():
            self.logout(user)
        # A session may expire mid-match. Preserve reconnectable seats until
        # settlement or lease expiry, then drop any seats that never returned.
        for user, in self.sql("""SELECT s.user FROM seats s JOIN pvp_parties p ON p.room=s.room
                                WHERE NOT EXISTS (SELECT 1 FROM sessions WHERE user=s.user)
                                  AND NOT EXISTS (SELECT 1 FROM roster WHERE user=s.user AND ticket IS NOT NULL)""").fetchall():
            self.leave(user)
        for table in ("offers", "invites", "strikes", "penalties"):
            self.sql(f"DELETE FROM {table} WHERE expires<=?", (now,))

    def logout(self, user, *, erase=False):
        if erase or not self.active(user):
            self.leave(user)
        self.sql("DELETE FROM sessions WHERE user=?", (user,))
        self.sql("DELETE FROM invites WHERE target=?", (user,))

    def reset_party(self, room):
        self.sql("DELETE FROM pvp_queue WHERE room=?", (room,))
        self.sql("UPDATE pvp_parties SET epoch=epoch+1 WHERE room=?", (room,))
        self.sql("UPDATE seats SET ready=0 WHERE room=?", (room,))

    def leave(self, user):
        room = self.one("SELECT room FROM seats WHERE user=?", user)
        if room is None:
            return
        self.sql("DELETE FROM seats WHERE user=?", (user,))
        self.reset_party(room)
        if self.one("SELECT host FROM rooms WHERE id=?", room) == user:
            self.sql("DELETE FROM invites WHERE room=?", (room,))
            successor = self.one("SELECT user FROM seats WHERE room=? ORDER BY seq LIMIT 1", room)
            if successor:
                self.sql("UPDATE rooms SET host=? WHERE id=?", (successor, room))
            else:
                self.sql("DELETE FROM rooms WHERE id=?", (room,))
                self.sql("DELETE FROM kicks WHERE room=?", (room,))
                self.sql("DELETE FROM strikes WHERE room=?", (room,))

    def login(self, route, data):
        check(data.get("version") == VERSION, "version", 409)
        token = secrets.token_urlsafe(32)
        out = {"token": token}
        if route == "register":
            name = data.get("name")
            folded = callsign(name)
            check(not self.one("SELECT id FROM accounts WHERE folded=?", folded), "taken", 409)
            key = out["key"] = secrets.token_urlsafe(32)
            user = self.sql("INSERT INTO accounts(name,folded,recovery) VALUES(?,?,?)",
                            (name, folded, digest(key))).lastrowid
        else:
            key = data.get("key")
            check(type(key) is str and TOKEN.fullmatch(key), "credentials", 401)
            user = self.one("SELECT id FROM accounts WHERE recovery=?", digest(key))
            check(user, "credentials", 401)
        self.sql("INSERT OR REPLACE INTO sessions VALUES(?,?,?)", (user, digest(token), self.clock()+SESSION_TTL))
        out["id"] = user
        return out

    def target(self, user, data):
        other = self.one("SELECT id FROM accounts WHERE folded=?", callsign(data.get("name")))
        check(other and other != user, "target", 404)
        return other

    def friends(self, user, other):
        return self.one("SELECT count(*) FROM links WHERE (sender=? AND target=?) OR (sender=? AND target=?)",
                        user, other, other, user) == 2

    def guild(self, user):
        return self.one("SELECT guild FROM members WHERE user=?", user)

    def quit_guild(self, user):
        guild = self.guild(user)
        self.sql("DELETE FROM members WHERE user=?", (user,))
        if guild and self.one("SELECT owner FROM guilds WHERE id=?", guild) == user:
            self.sql("DELETE FROM offers WHERE guild=?", (guild,))
            next_owner = self.one("SELECT min(user) FROM members WHERE guild=?", guild)
            if next_owner:
                self.sql("UPDATE guilds SET owner=? WHERE id=?", (next_owner, guild))
            else:
                self.sql("DELETE FROM guilds WHERE id=?", (guild,))

    def contacts(self, user):
        def names(query):
            return sorted(name for name, in self.sql(query, (user,)))
        return {
            "friends": names("""SELECT a.name FROM accounts a JOIN links x ON x.sender=a.id
                JOIN links y ON y.target=a.id AND y.sender=x.target WHERE x.target=?"""),
            "requests": names("""SELECT a.name FROM accounts a JOIN links x ON x.sender=a.id WHERE x.target=?
                AND NOT EXISTS(SELECT 1 FROM links y WHERE y.sender=x.target AND y.target=a.id)"""),
            "guild": self.guild(user),
            "members": names("""SELECT a.name FROM accounts a JOIN members m ON m.user=a.id
                WHERE m.guild=(SELECT guild FROM members WHERE user=?)"""),
            "offers": [{"guild": g, "name": n} for g, n in self.sql(
                "SELECT guild,name FROM offers JOIN guilds ON guild=id WHERE target=?", (user,))],
            "invites": [r for r, in self.sql("SELECT room FROM invites WHERE target=?", (user,))],
        }

    def admit(self, user, room, role):
        self.reset_party(room)
        self.sql("INSERT INTO seats(room,user,role) VALUES(?,?,?)", (room, user, role))
        self.sql("DELETE FROM invites WHERE target=?", (user,))
        return {"lobby": room, "players": self.one("SELECT count(*) FROM seats WHERE room=?", room)}

    def lock(self, pin):
        return hmac.digest(self.salt, pin.encode("ascii"), "sha256") if pin else None

    def check_pin(self, user, room, lock, pin):
        if not lock or self.one("SELECT 1 FROM invites WHERE target=? AND room=?", user, room):
            return
        check(self.one("SELECT count(*) FROM strikes WHERE user=?", user) < 3 and
              self.one("SELECT count(*) FROM strikes WHERE room=?", room) < 10, "rate", 429)
        if not PIN.fullmatch(pin) or not hmac.compare_digest(self.lock(pin), lock):
            self.sql("INSERT INTO strikes VALUES(?,?,?)", (user, room, self.clock()+PIN_WINDOW))
            # A rejected PIN is the only failed mutation that must survive a rollback.
            self.db.commit()
            raise Rejected(403, "pin")

    def active(self, user):
        return self.one("SELECT mission FROM roster WHERE user=? AND ticket IS NOT NULL", user)

    @staticmethod
    def mission_id(d):
        value = d.get("mission")
        check(type(value) is str and MISSION_ID.fullmatch(value), "mission")
        return value

    def prepare(self, route, d, user):
        room = number(d.get("lobby"), "lobby", 1, 2147483647)
        check(self.one("SELECT room FROM seats WHERE user=?", user) == room, "membership", 403)
        check(not self.party_size(room), "format", 409)
        if route == "ready":
            check(type(d.get("ready")) is bool, "ready")
            self.sql("UPDATE seats SET ready=? WHERE user=?", (d["ready"], user))
            return {"ok": True}
        check(self.one("SELECT host FROM rooms WHERE id=?", room) == user, "host", 403)
        check(self.server_digest, "unavailable", 503)
        seats = self.sql("SELECT user,role,ready FROM seats WHERE room=? ORDER BY seq", (room,)).fetchall()
        check(2 <= len(seats) <= 3 and all(s[2] for s in seats), "unready", 409)
        nonce = secrets.token_bytes(32)
        key = self.issue("mission", nonce)
        self.sql("""INSERT INTO missions(mission,nonce,room,map,host,expires)
                    SELECT ?,?,id,map,host,? FROM rooms WHERE id=?""",
                 (digest(key), nonce, self.clock()+HANDOFF_TTL, room))
        for seq, (member, role, _) in enumerate(seats):
            self.sql("INSERT INTO roster(mission,seq,user,role,ticket) VALUES(?,?,?,?,?)",
                     (digest(key), seq, member, role, digest(self.issue(f'ticket:{member}', nonce))))
        # Consume the exact lobby in the same transaction. No stale invites, roles or host changes.
        for table in ("invites", "kicks", "strikes", "seats"):
            self.sql(f"DELETE FROM {table} WHERE room=?", (room,))
        self.sql("DELETE FROM rooms WHERE id=?", (room,))
        return {"mission": key, "lobby": room}

    def party_size(self, room):
        return self.one("SELECT size FROM pvp_parties WHERE room=?", room)

    def party_busy(self, room):
        return self.one("SELECT 1 FROM pvp_runs WHERE blue=? OR red=?", room, room)

    def party_state(self, room, user):
        size, mode, epoch, last, host = self.sql("""SELECT size,mode,epoch,last_map,host FROM pvp_parties
                JOIN rooms ON rooms.id=room WHERE room=?""", (room,)).fetchone()
        members = [{"name": n, "role": r, "ready": bool(y), "host": uid == host}
                   for uid, n, r, y in self.sql("""SELECT user,name,role,ready FROM seats
                   JOIN accounts ON user=id WHERE room=? ORDER BY seq""", (room,))]
        state = "queued" if self.one("SELECT 1 FROM pvp_queue WHERE room=?", room) else "party"
        out = {"lobby": room, "size": size, "mode": mode, "epoch": epoch, "last_map": last,
               "host": user == host, "members": members, "state": state}
        if self.party_busy(room):
            out["state"] = "matched"
            out["match"] = self.personal("current", {}, user)
        return out

    def party_request(self, route, d, user):
        room = self.one("SELECT room FROM seats WHERE user=?", user)
        check(room and self.party_size(room), "party", 404)
        if route == "pvp-state":
            # A poll also wakes a delayed rematch. There is no background job.
            if self.one("SELECT 1 FROM pvp_queue WHERE room=?", room):
                self.pair(room)
            return self.party_state(room, user)
        check(number(d.get("lobby"), "lobby", 1, 2147483647) == room, "membership", 403)
        check(not self.party_busy(room), "busy", 409)
        epoch = number(d.get("epoch"), "epoch", 1, 2147483647)
        check(epoch == self.one("SELECT epoch FROM pvp_parties WHERE room=?", room), "stale", 409)
        if route == "pvp-mode":
            check(user == self.one("SELECT host FROM rooms WHERE id=?", room), "host", 403)
            mode = number(d.get("mode"), "mode", 0, 4)
            if mode != self.one("SELECT mode FROM pvp_parties WHERE room=?", room):
                self.sql("UPDATE pvp_parties SET mode=? WHERE room=?", (mode, room))
                self.reset_party(room)
        else:
            ready = True if route == "pvp-continue" else d.get("ready")
            check(type(ready) is bool, "ready")
            if ready:
                check(not self.one("SELECT 1 FROM penalties WHERE user=?", user), "penalty", 403)
                self.sql("UPDATE seats SET ready=1 WHERE user=?", (user,))
                count = self.one("SELECT count(*) FROM seats WHERE room=? AND ready=1", room)
                if count == self.party_size(room):
                    self.sql("INSERT OR IGNORE INTO pvp_queue(room,since) VALUES(?,?)", (room, self.clock()))
                    self.pair(room)
            elif self.one("SELECT ready FROM seats WHERE user=?", user):
                self.reset_party(room)
        return self.party_state(room, user)

    def pair(self, room):
        # Only the requesting party can be newly queued or retry a delayed
        # rematch. Prefer the oldest compatible *other* opponent. Both parties
        # must have waited for an alternative before accepting a rematch.
        own = self.sql("""SELECT size,mode,last_map,rival,since FROM pvp_parties
                          JOIN pvp_queue USING(room) WHERE room=?""", (room,)).fetchone()
        if not own:
            return
        size, mode, previous, rival, since = own
        candidate = self.sql("""SELECT room,mode,last_map FROM pvp_parties JOIN pvp_queue USING(room)
            WHERE room<>:self AND size=:size AND (mode=:mode OR mode=0 OR :mode=0)
            AND ((room<>coalesce(:rival,-1) AND coalesce(rival,-1)<>:self)
                 OR max(since,:since)<=:cutoff)
            ORDER BY (room=coalesce(:rival,-1) OR coalesce(rival,-1)=:self), seq LIMIT 1""",
            {"self": room, "size": size, "mode": mode, "rival": rival, "since": since,
             "cutoff": self.clock()-REMATCH_DELAY}).fetchone()
        if not candidate:
            return
        other, pick, other_previous = candidate
        level = secrets.choice([n for n in range(1, 31) if n not in (previous, other_previous)])
        rules = mode or pick or secrets.choice((1, 2, 3, 4))
        nonce = secrets.token_bytes(32)
        run = digest(self.issue("mission", nonce))
        self.sql("""INSERT INTO missions(mission,nonce,room,map,host,expires)
                    SELECT ?,?,id,?,host,? FROM rooms WHERE id=?""",
                 (run, nonce, level, self.clock()+HANDOFF_TTL, other))
        self.sql("INSERT INTO pvp_runs VALUES(?,?,?,?,?)", (run, other, room, size, rules))
        for team, party in enumerate((other, room)):
            seats = self.sql("""SELECT user,role FROM seats JOIN sessions USING(user)
                                WHERE room=? AND ready=1 ORDER BY seq""", (party,)).fetchall()
            check(len(seats) == size, "unready", 409)
            for i, (member, role) in enumerate(seats):
                check(not self.active(member), "busy", 409)
                check(not self.one("SELECT 1 FROM penalties WHERE user=?", member), "penalty", 403)
                self.sql("INSERT INTO roster(mission,seq,user,role,ticket) VALUES(?,?,?,?,?)",
                         (run, 2*i+team, member, role, digest(self.issue(f"ticket:{member}", nonce))))
            self.reset_party(party)
            self.sql("DELETE FROM invites WHERE room=?", (party,))

    def personal(self, route, d, user):
        if route == "current":
            row = self.sql("""SELECT nonce,room,map FROM missions JOIN roster USING(mission)
                              WHERE user=? AND ticket IS NOT NULL""", (user,)).fetchone()
            check(row, "mission", 404)
            key = self.issue("mission", row[0])
            check(hmac.compare_digest(self.active(user), digest(key)), "recovery", 503)
            info = {"mission": key, "lobby": row[1], "map": row[2]}
            pvp = self.sql("""SELECT size,mode,seq%2 FROM pvp_runs JOIN roster USING(mission)
                              WHERE mission=? AND user=?""", (digest(key), user)).fetchone()
            if pvp:
                info.update(size=pvp[0], mode=pvp[1], team=pvp[2])
            return info
        key = self.mission_id(d)
        if route == "ticket":
            nonce = self.one("SELECT nonce FROM missions WHERE mission=?", digest(key))
            check(nonce, "mission", 404)
            row = self.sql("SELECT role,ticket FROM roster WHERE mission=? AND user=?", (digest(key), user)).fetchone()
            check(row and row[1], "membership", 403)
            return {"id": user, "role": row[0], "ticket": self.restore_ticket(user, nonce, row[1])}
        row = self.sql("""SELECT map,won,reward FROM outcomes JOIN results USING(mission)
                          WHERE mission=? AND user=?""", (key, user)).fetchone()
        if not row:
            check(self.one("SELECT 1 FROM roster WHERE mission=? AND user=?", digest(key), user), "membership", 403)
            raise Rejected(409, "pending")
        info = {"mission": key, "map": row[0], "won": bool(row[1]), "reward": bool(row[2])}
        pvp = self.sql("""SELECT winner,size,mode,team FROM pvp_outcomes JOIN pvp_sides USING(mission)
                          WHERE mission=? AND user=?""", (key, user)).fetchone()
        if pvp:
            info.update(won=pvp[0] == pvp[3], winner=pvp[0], size=pvp[1], mode=pvp[2], team=pvp[3])
        return info

    def finish_arena(self, d, key, room, run, level, pvp, claim):
        winner = number(d.get("winner"), "winner", 0, 2)
        blue, red, size, mode = pvp
        # Both sides earn participation rewards. A released spectator keeps
        # the same frozen team as at handoff, even if now in another party.
        seats = self.sql("""SELECT user,seq%2,forfeited FROM roster JOIN accounts ON user=id
                            WHERE mission=? ORDER BY seq""", (run,)).fetchall()
        rewards = sum(not quit_early for _, _, quit_early in seats)
        self.sql("""INSERT INTO outcomes(mission,room,map,won,receipt,rewards,claim) VALUES(?,?,?,?,?,?,?)""",
                 (key, room, level, winner == 0, digest(f"pvp:{key}:{winner}"), rewards, claim))
        self.sql("INSERT INTO pvp_outcomes VALUES(?,?,?,?)", (key, winner, size, mode))
        for uid, team, quit_early in seats:
            self.sql("INSERT INTO results VALUES(?,?,?)", (key, uid, not quit_early))
            self.sql("INSERT INTO pvp_sides VALUES(?,?,?)", (key, uid, team))
        for party, rival in ((blue, red), (red, blue)):
            self.sql("UPDATE pvp_parties SET last_map=?,rival=?,epoch=epoch+1 WHERE room=?", (level, rival, party))
        self.sql("DELETE FROM missions WHERE mission=?", (run,))
        return {"mission": key, "winner": winner, "duplicate": False, "rewards": rewards}

    def server_call(self, route, d, token):
        check(self.server_digest and type(token) is str and SERVER_KEY.fullmatch(token)
              and hmac.compare_digest(self.server_digest, digest(token)), "authority", 403)
        key = self.mission_id(d)
        room = number(d.get("lobby"), "lobby", 1, 2147483647)
        claim = None
        if "claim" in d:
            check(type(d["claim"]) is str and MISSION_ID.fullmatch(d["claim"]), "claim")
            claim = digest(d["claim"])
        old = self.sql("SELECT receipt,rewards,claim,map,won FROM outcomes WHERE mission=? AND room=?",
                       (key, room)).fetchone()
        if old:
            finished = self.sql("SELECT winner,size,mode FROM pvp_outcomes WHERE mission=?", (key,)).fetchone()
            if finished:
                check(claim == old[2], "authority", 403)
                if route == "handoff":
                    return {"mission": key, "lobby": room, "map": old[3], "finished": True,
                            "winner": finished[0], "size": finished[1], "mode": finished[2], "rewards": old[1]}
                check(route == "pvp-finish", "format", 409)
                check(number(d.get("winner"), "winner", 0, 2) == finished[0], "conflict", 409)
                return {"mission": key, "winner": finished[0], "duplicate": True, "rewards": old[1]}
            check(route != "pvp-finish", "format", 409)
        if route == "handoff" and old and claim:
            check(old[2] == claim, "claimed", 409)
            return {"mission": key, "lobby": room, "map": old[3], "finished": True,
                    "won": bool(old[4]), "rewards": old[1]}
        if route == "finish":
            won, ids = d.get("won"), d.get("eligible")
            check(type(won) is bool and type(ids) is list and len(ids) <= 3, "result")
            eligible = {number(x, "member", 1, 2147483647) for x in ids}
            check(len(eligible) == len(ids) and (won or not ids), "result")
            receipt = digest(f"{key}:{int(won)}:" + ",".join(map(str, sorted(eligible))))
            if old:
                check(claim == old[2], "authority", 403)
                check(receipt == old[0], "conflict", 409)
                return {"mission": key, "duplicate": True, "rewards": old[1]}
        run = digest(key)
        row = self.sql("SELECT map,host,running,nonce,claim FROM missions WHERE mission=? AND room=?",
                       (run, room)).fetchone()
        check(row, "mission", 404)
        level, host, running, nonce, owner = row
        check(hmac.compare_digest(self.issue("mission", nonce), key), "recovery", 503)
        pvp = self.sql("SELECT blue,red,size,mode FROM pvp_runs WHERE mission=?", (run,)).fetchone()
        if pvp:
            check(route != "finish", "format", 409)
            check(claim, "claim")
        else:
            check(route != "pvp-finish", "format", 409)
        if route == "handoff":
            if running:
                # A retry cannot rotate the credential or extend the lease.
                check(claim and owner == claim, "claimed", 409)
            else:
                if claim:
                    check(not self.one("SELECT 1 FROM missions WHERE claim=? UNION ALL "
                                       "SELECT 1 FROM outcomes WHERE claim=?", claim, claim), "claimed", 409)
                self.sql("UPDATE missions SET running=1,expires=?,claim=? WHERE mission=?",
                         (self.clock()+MISSION_TTL, claim, run))
            members = []
            for uid, name, role, ticket, forfeited in self.sql(
                    """SELECT user,name,role,ticket,forfeited FROM roster LEFT JOIN accounts ON id=user
                       WHERE mission=? ORDER BY seq""", (run,)):
                entry = {"id": uid, "name": name or "", "role": role, "ticket": None}
                if ticket:
                    entry["ticket"] = self.restore_ticket(uid, nonce, ticket)
                else:
                    entry["forfeited"] = bool(forfeited)
                members.append(entry)
            info = {"mission": key, "lobby": room, "map": level, "host": host, "members": members}
            if pvp:
                info.update(size=pvp[2], mode=pvp[3])
                for i, member in enumerate(members):
                    member["team"] = i % 2
            return info
        check(running, "pending", 409)
        check(owner == claim, "authority", 403)
        if route == "pvp-finish":
            return self.finish_arena(d, key, room, run, level, pvp, claim)
        if route in ("release", "forfeit"):
            member = number(d.get("id"), "member", 1, 2147483647)
            forfeited = route == "forfeit"
            slot = self.sql("""SELECT ticket,forfeited FROM roster JOIN accounts ON id=user
                               WHERE mission=? AND user=?""", (run, member)).fetchone()
            check(slot, "membership", 403)
            if slot[0] is None:
                check(claim and slot[1] == forfeited, "membership", 403)
                return {"ok": True}
            self.sql("UPDATE roster SET ticket=NULL,forfeited=? WHERE user=? AND mission=?", (forfeited, member, run))
            if pvp:
                self.leave(member)
            if forfeited:
                self.sql("INSERT INTO penalties VALUES(?,?)", (member, self.clock()+PENALTY_TTL))
            return {"ok": True}
        # Eligibility belongs to this immutable roster even if an observer is already in a new match.
        roster = {uid for uid, in self.sql("SELECT user FROM roster WHERE mission=? AND forfeited=0", (run,))}
        check(eligible <= roster, "membership", 403)
        existing = {uid for uid, in self.sql("SELECT user FROM roster JOIN accounts ON user=id WHERE mission=?", (run,))}
        rewards = len(existing & eligible)
        self.sql("""INSERT INTO outcomes(mission,room,map,won,receipt,rewards,claim) VALUES(?,?,?,?,?,?,?)""",
                 (key, room, level, won, receipt, rewards, claim))
        for uid in existing:
            self.sql("INSERT INTO results VALUES(?,?,?)", (key, uid, uid in eligible))
        self.sql("DELETE FROM missions WHERE mission=?", (run,))
        return {"mission": key, "duplicate": False, "rewards": rewards}

    def dispatch(self, route, d, token):
        if route == "health":
            return {"version": VERSION, "schema": self.one("PRAGMA user_version"),
                    "sessions": self.one("SELECT count(*) FROM sessions"),
                    "lobbies": self.one("SELECT count(*) FROM rooms"), "counts": dict(self.counters)}
        check(route in FIELDS, "unknown", 404)
        check(type(d) is dict and not (d.keys() - set(FIELDS[route])), "fields")
        if route in ("register", "login"):
            return self.login(route, d)
        if route in ("handoff", "finish", "pvp-finish", "release", "forfeit"):
            return self.server_call(route, d, token)
        check(type(token) is str and TOKEN.fullmatch(token), "session", 401)
        user = self.one("SELECT user FROM sessions WHERE digest=?", digest(token))
        check(user, "session", 401)
        if route in ("pvp-state", "pvp-mode", "pvp-ready", "pvp-continue"):
            return self.party_request(route, d, user)
        if route in ("ready", "start"):
            return self.prepare(route, d, user)
        if route in ("current", "ticket", "result"):
            return self.personal(route, d, user)
        if route == "logout":
            self.logout(user)
        elif route == "delete":
            key = d.get("key")
            check(type(key) is str and TOKEN.fullmatch(key) and
                  self.one("SELECT id FROM accounts WHERE recovery=?", digest(key)) == user, "credentials", 403)
            self.logout(user, erase=True)
            self.quit_guild(user)
            # Cancel an unclaimed handoff, otherwise drop the ticket and preserve only a temporary
            # numeric seat until the trusted server closes that match. Never reassign it by name.
            self.sql("DELETE FROM missions WHERE running=0 AND mission IN (SELECT mission FROM roster WHERE user=?)",
                     (user,))
            self.sql("UPDATE roster SET ticket=NULL WHERE user=?", (user,))
            self.sql("DELETE FROM penalties WHERE user=?", (user,))
            for table in ("offers", "kicks"):
                self.sql(f"DELETE FROM {table} WHERE target=?", (user,))
            # Keep the room's aggregate budget after an account is erased.
            self.sql("UPDATE strikes SET user=NULL WHERE user=?", (user,))
            self.sql("DELETE FROM accounts WHERE id=?", (user,))
        elif route == "contacts":
            return self.contacts(user)
        elif route in ("friend", "unfriend"):
            other = self.target(user, d)
            if route == "friend":
                self.sql("INSERT OR IGNORE INTO links VALUES(?,?)", (user, other))
            else:
                self.sql("DELETE FROM links WHERE (sender=? AND target=?) OR (sender=? AND target=?)",
                         (user, other, other, user))
            return {"mutual": self.friends(user, other)}
        elif route in ("guild", "guild-accept"):
            check(not self.guild(user), "membership", 409)
            if route == "guild":
                name = d.get("name")
                folded = callsign(name)
                check(not self.one("SELECT id FROM guilds WHERE folded=?", folded), "taken", 409)
                guild = self.sql("INSERT INTO guilds(name,folded,owner) VALUES(?,?,?)",
                                 (name, folded, user)).lastrowid
            else:
                guild = number(d.get("guild"), "guild", 1, 2147483647)
                check(self.one("SELECT 1 FROM offers WHERE target=? AND guild=?", user, guild), "offer", 403)
            self.sql("INSERT INTO members VALUES(?,?)", (user, guild))
            self.sql("DELETE FROM offers WHERE target=?", (user,))
            return {"guild": guild}
        elif route == "guild-offer":
            guild = self.one("SELECT id FROM guilds WHERE owner=?", user)
            check(guild, "owner", 403)
            other = self.target(user, d)
            check(not self.guild(other), "membership", 409)
            self.sql("INSERT OR REPLACE INTO offers VALUES(?,?,?)", (other, guild, self.clock()+INVITE_TTL))
        elif route == "guild-leave":
            self.quit_guild(user)
        elif route == "list":
            return {"lobbies": [{"lobby": room, "players": count, "private": bool(lock), "map": level, "host": host}
                    for room, count, lock, level, host in self.sql("""SELECT r.id,count(*),r.lock,r.map,a.name
                        FROM rooms r JOIN accounts a ON r.host=a.id JOIN seats s ON s.room=r.id
                        WHERE NOT EXISTS (SELECT 1 FROM pvp_parties WHERE room=r.id)
                        GROUP BY r.id ORDER BY r.id""")]}
        elif route == "leave":
            check(not self.active(user), "busy", 409)
            self.leave(user)
        elif route in ("create", "pvp-create", "join"):
            check(not self.one("SELECT 1 FROM penalties WHERE user=?", user), "penalty", 403)
            check(not self.one("SELECT room FROM seats WHERE user=?", user) and not self.active(user), "busy", 409)
            role = number(d.get("role", 0), "role", 0, 5)
            pin = d.get("pin", "")
            check(type(pin) is str, "pin")
            if route == "pvp-create":
                check(self.server_digest, "unavailable", 503)
                size = number(d.get("size"), "size", 1, 5)
                check(size in (1, 3, 5), "size")
                mode = number(d.get("mode", 0), "mode", 0, 4)
                room = self.sql("INSERT INTO rooms(host,map) VALUES(?,0)", (user,)).lastrowid
                self.sql("INSERT INTO pvp_parties(room,size,mode) VALUES(?,?,?)", (room, size, mode))
                self.admit(user, room, role)
                return self.party_state(room, user)
            if route == "create":
                level = number(d.get("map", 1), "map", 1, 21)
                check(level != 16, "map")
                check(not pin or PIN.fullmatch(pin), "pin")
                room = self.sql("INSERT INTO rooms(host,map,lock) VALUES(?,?,?)",
                                (user, level, self.lock(pin))).lastrowid
            else:
                room = number(d.get("lobby"), "lobby", 1, 2147483647)
                check(self.one("SELECT id FROM rooms WHERE id=?", room), "room", 404)
                check(not self.one("SELECT 1 FROM kicks WHERE target=? AND room=?", user, room), "kicked", 403)
                size = self.party_size(room)
                if size:
                    check(self.one("SELECT 1 FROM invites WHERE target=? AND room=?", user, room), "invite", 403)
                    check(not self.party_busy(room), "busy", 409)
                check(self.one("SELECT count(*) FROM seats WHERE room=?", room) < (size or 3), "full", 409)
                self.check_pin(user, room, self.one("SELECT lock FROM rooms WHERE id=?", room), pin)
            return self.admit(user, room, role)
        else:
            room = self.one("SELECT room FROM seats WHERE user=?", user)
            check(room, "room", 404)
            if route == "room":
                return {"lobby": room, "members": [{"name": n, "role": r, "ready": bool(y)} for n, r, y in self.sql(
                    "SELECT name,role,ready FROM seats JOIN accounts ON user=id WHERE room=? ORDER BY seq", (room,))]}
            check(not self.party_busy(room), "busy", 409)
            if route == "choose":
                role = number(d.get("role"), "role", 0, 5)
                if self.one("SELECT role FROM seats WHERE user=?", user) != role:
                    self.reset_party(room)
                    self.sql("UPDATE seats SET role=? WHERE user=?", (role, user))
            else:
                check(self.one("SELECT host FROM rooms WHERE id=?", room) == user, "host", 403)
                other = self.target(user, d)
                current = self.one("SELECT room FROM seats WHERE user=?", other)
                if route == "invite":
                    check(not current and not self.active(other), "busy", 409)
                    limit = self.party_size(room) or 3
                    check(self.one("SELECT count(*) FROM seats WHERE room=?", room) < limit, "full", 409)
                    via = d.get("via", "name")
                    check(via == "name" or (via == "friend" and self.friends(user, other)) or
                          (via == "guild" and self.guild(user) and self.guild(user) == self.guild(other)), "via", 403)
                    self.sql("DELETE FROM kicks WHERE target=? AND room=?", (other, room))
                    self.sql("INSERT OR REPLACE INTO invites VALUES(?,?,?)", (other, room, self.clock()+INVITE_TTL))
                elif route == "kick":
                    check(current == room, "target", 404)
                    self.leave(other)
                    self.sql("INSERT INTO kicks VALUES(?,?)", (other, room))
                else:
                    raise Rejected(404, "unknown")
        return {"ok": True}
