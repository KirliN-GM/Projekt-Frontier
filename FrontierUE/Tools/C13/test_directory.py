"""Run from Tools/C13 with python -B -m unittest -v. Only synthetic local profiles."""
import contextlib
import http.client
import io
import json
from pathlib import Path
import sqlite3
import tempfile
import threading
import unittest
from concurrent.futures import ThreadPoolExecutor

from directory import Directory, migrate, VERSION, PIN_WINDOW, SESSION_TTL, INVITE_TTL
from server import Lab


class Rules(unittest.TestCase):
    def setUp(self):
        self.now = 123
        self.db = Directory(clock=lambda: self.now)
        self.addCleanup(self.db.close)
        self.a, self.b, self.c, self.d = [self.account(n) for n in ("Host7", "Łódź9", "Robot", "Pilot4")]

    def account(self, name):
        return self.call({}, "register", name=name, version=VERSION)

    def call(self, who, route, expected=200, **payload):
        status, response = self.db.request(route, payload, who.get("token", ""))
        self.assertEqual(status, expected, response.get("error", "unexpected success"))
        return response

    def test_strict_version(self):
        self.call({}, "register", 409, name="Old", version="0.1.11")
        self.call({}, "login", 409, key=self.a["key"], version="0.1.13")
        self.call({}, "login", 401, key=self.a["token"], version=VERSION)
        self.call({"token": self.a["key"]}, "list", 401)
        self.call({}, "list", 401)
        self.call(self.a, "choose", 400, user=self.b["id"], role=3)

    def test_name(self):
        self.call({}, "register", 409, name="ŁÓDŹ9", version=VERSION)
        for invalid in ("  AAA", "AA ", "123-", "O'neil", "T" * 21, "DC", "ab\n", "a📡b", 123, "a\ud800b"):
            self.call({}, "register", 400, name=invalid, version=VERSION)
        for valid in ("007", "O5m1B", "Ý" * 20):
            self.account(valid)

    def test_relogin_logout(self):
        old = self.a
        new = self.call({}, "login", key=old["key"], version=VERSION)
        self.assertEqual(old["id"], new["id"])
        self.call(old, "list", 401)
        self.call(new, "create")
        self.call(new, "logout")
        self.call(new, "list", 401)
        self.assertEqual(self.call(self.b, "list")["lobbies"], [])

    def test_session_deadline_promotes_next_host(self):
        r = self.call(self.a, "create", pin="077")["lobby"]
        self.now += 1
        late = self.account("Late")
        self.call(late, "join", lobby=r, pin="077")
        self.now += SESSION_TTL - 1
        self.call(self.a, "list", 401)
        rooms = self.call(late, "list")["lobbies"]
        self.assertEqual(rooms[0]["host"], "Late")
        self.now += 1
        self.assertEqual(self.call({}, "health")["lobbies"], 0)

    def test_all_campaign_ids(self):
        for level in (*range(1, 16), *range(17, 22)):
            self.call(self.a, "create", map=level)
            self.assertEqual(level, self.call(self.d, "list")["lobbies"][0]["map"])
            self.call(self.a, "leave")
        for bad in (16, -1, 0, 22, "2", True, 1.0, None):
            self.call(self.a, "create", 400, map=bad)
        for bad in (-1, 6, False):
            self.call(self.a, "create", 400, role=bad)
        for pin in ("٠٠٧", "7", "1234", 77, "005 "):
            self.call(self.a, "create", 400, pin=pin)

    def test_roster_and_selection(self):
        room = self.call(self.a, "create", role=4)["lobby"]
        self.call(self.b, "join", lobby=room, role=5)
        self.call(self.c, "join", lobby=room, role=5)
        self.call(self.a, "choose", role=5)
        rows = self.call(self.b, "room")["members"]
        self.assertEqual([x["role"] for x in rows], [5, 5, 5])
        self.assertEqual([x["name"] for x in rows], ["Host7", "Łódź9", "Robot"])
        self.call(self.d, "room", 404)
        self.assertEqual(self.call(self.d, "join", 409, lobby=room)["error"], "full")
        self.assertEqual(self.call(self.b, "create", 409)["error"], "busy")
        self.assertEqual(self.call(self.d, "list")["lobbies"][0]["players"], 3)
        self.call(self.b, "kick", 403, name="Robot")
        self.call(self.b, "invite", 403, name="Pilot4")

    def test_invite_one_use_and_kick(self):
        room = self.call(self.a, "create", pin="001")["lobby"]
        self.call(self.a, "invite", name="łÓDŹ9")
        self.assertEqual([room], self.call(self.b, "contacts")["invites"])
        self.call(self.b, "join", lobby=room)
        self.call(self.b, "leave")
        self.call(self.b, "join", 403, lobby=room)
        self.call(self.b, "join", lobby=room, pin="001")
        self.call(self.a, "kick", name="Łódź9")
        self.assertEqual(self.call(self.b, "join", 403, lobby=room, pin="001")["error"], "kicked")
        self.call(self.a, "invite", name="Łódź9")
        self.call(self.b, "join", lobby=room)

    def test_invite_invalidation(self):
        room = self.call(self.a, "create", pin="010")["lobby"]
        self.call(self.a, "invite", name="Robot")
        self.now += INVITE_TTL
        self.call(self.c, "join", 403, lobby=room)
        self.call(self.a, "invite", name="Robot")
        self.call(self.c, "create")
        self.call(self.c, "leave")
        self.call(self.c, "join", 403, lobby=room)
        self.call(self.a, "invite", name="Robot")
        self.call(self.b, "join", lobby=room, pin="010")
        self.call(self.a, "leave")
        self.call(self.c, "join", 403, lobby=room)
        self.call(self.b, "invite", name="Robot")
        self.call(self.c, "join", lobby=room)

    def test_pin_user_and_room(self):
        r = self.call(self.a, "create", pin="011")["lobby"]
        for _ in range(3):
            self.call(self.c, "join", 403, lobby=r, pin="100")
        self.call(self.c, "join", 429, lobby=r, pin="011")
        other = self.call({}, "login", key=self.c["key"], version=VERSION)
        self.call(other, "join", 429, lobby=r, pin="011")
        for i in range(7):
            self.call(self.account(f"Guest{i}"), "join", 403, lobby=r, pin="100")
        self.call(self.b, "join", 429, lobby=r, pin="011")
        self.call(self.a, "invite", name="Pilot4")
        self.call(self.d, "join", lobby=r)
        self.now += PIN_WINDOW
        self.call(other, "join", lobby=r, pin="011")
        self.assertEqual(self.call({}, "health")["counts"]["pin"], 10)

    def test_friends(self):
        self.call(self.a, "create", pin="011")
        self.assertFalse(self.call(self.a, "friend", name="Robot")["mutual"])
        self.assertEqual(self.call(self.c, "contacts")["requests"], ["Host7"])
        self.call(self.a, "invite", 403, via="friend", name="Robot")
        self.assertTrue(self.call(self.c, "friend", name="host7")["mutual"])
        self.assertEqual(self.call(self.a, "contacts")["friends"], ["Robot"])
        self.call(self.a, "invite", via="friend", name="ROBOT")
        self.call(self.c, "unfriend", name="Host7")
        self.assertEqual(self.call(self.a, "contacts")["friends"], [])
        self.call(self.a, "invite", 403, via="friend", name="Robot")

    def test_room_budget_survives_account_erasure(self):
        room = self.call(self.a, "create", pin="543")["lobby"]
        for i in range(10):
            guest = self.account(f"Guest{i}")
            self.call(guest, "join", 403, lobby=room, pin="009")
            self.call(guest, "delete", key=guest["key"])
        self.assertEqual(self.db.one("SELECT count(user) FROM strikes"), 0)
        self.call(self.b, "join", 429, lobby=room, pin="543")
        self.now += PIN_WINDOW
        self.call(self.b, "join", lobby=room, pin="543")

    def test_departing_owner_transfers_guild(self):
        guild = self.call(self.a, "guild", name="Nova")["guild"]
        self.call(self.a, "guild-offer", name="Robot")
        self.call(self.c, "guild-accept", guild=guild)
        self.call(self.a, "guild-offer", name="Pilot4")
        self.call(self.a, "delete", key=self.a["key"])
        self.assertEqual(self.call(self.c, "contacts")["members"], ["Robot"])
        self.assertEqual(self.call(self.d, "contacts")["offers"], [])
        self.call(self.c, "guild-offer", name="Pilot4")
        self.call(self.d, "guild-accept", guild=guild)
        self.assertEqual(self.call(self.c, "contacts")["members"], ["Pilot4", "Robot"])

    def test_foreign_database_untouched(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "other.db"
            for version in (0, 1, 2, 9):
                with contextlib.closing(sqlite3.connect(path)) as db:
                    db.execute("CREATE TABLE IF NOT EXISTS other(x)")
                    db.execute(f"PRAGMA user_version={version}")
                    db.commit()
                before = path.read_bytes()
                with self.assertRaises(ValueError):
                    Directory(path)
                self.assertEqual(before, path.read_bytes())

    def test_guild(self):
        self.call(self.a, "create", pin="001")
        self.call(self.a, "invite", 403, via="guild", name="Robot")
        g = self.call(self.a, "guild", name="Stacja")["guild"]
        self.call(self.b, "guild", 409, name="STACJA")
        self.call(self.c, "guild-accept", 403, guild=g)
        self.call(self.a, "guild-offer", name="Robot")
        self.assertEqual(self.call(self.c, "contacts")["offers"], [{"guild": g, "name": "Stacja"}])
        self.now += INVITE_TTL
        self.call(self.c, "guild-accept", 403, guild=g)
        self.call(self.a, "guild-offer", name="Robot")
        self.call(self.c, "guild-accept", guild=g)
        self.call(self.c, "guild-offer", 403, name="Pilot4")
        self.assertEqual(self.call(self.c, "contacts")["members"], ["Host7", "Robot"])
        self.call(self.a, "invite", via="guild", name="Robot")
        self.call(self.a, "guild-leave")
        self.call(self.c, "guild-offer", name="Pilot4")
        self.call(self.a, "invite", 403, via="guild", name="Robot")

    def test_account_erasure(self):
        self.call(self.a, "friend", name="Robot")
        self.call(self.c, "friend", name="Host7")
        self.call(self.a, "guild", name="Alpha")
        self.call(self.a, "guild-offer", name="Robot")
        self.call(self.a, "create", pin="123")
        self.call(self.a, "invite", name="Robot")
        self.call(self.a, "delete", 403, key=self.b["key"])
        self.call(self.a, "delete", key=self.a["key"])
        self.call(self.a, "list", 401)
        self.call({}, "login", 401, key=self.a["key"], version=VERSION)
        for field in ("friends", "offers", "invites"):
            self.assertFalse(self.call(self.c, "contacts")[field])
        self.assertNotEqual(self.account("Host7")["id"], self.a["id"])
        self.assertEqual(self.db.sql("PRAGMA foreign_key_check").fetchall(), [])

    def test_schema(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "dummy.db"
            with contextlib.closing(sqlite3.connect(path)) as db:
                migrate(db, 1)
                db.execute("INSERT INTO accounts VALUES(1,'Old','old',?)", (b"example",))
                db.commit()
                migrate(db)
                migrate(db, 1)
                self.assertEqual(db.execute("SELECT name FROM accounts").fetchone()[0], "Old")
            with contextlib.closing(Directory(path)) as one:
                _, auth = one.request("register", {"name": "Pilot", "version": VERSION})
                one.request("guild", {"name": "Test"}, auth["token"])
                one.request("create", {"pin": "192"}, auth["token"])
                with self.assertRaises(ValueError):
                    migrate(one.db, 1)
            raw = path.read_bytes()
            for field in ("token", "key"):
                self.assertFalse(auth[field].encode() in raw)
            with contextlib.closing(Directory(path)) as two:
                self.assertEqual(two.request("list", {}, auth["token"])[0], 401)
                _, new = two.request("login", {"key": auth["key"], "version": VERSION})
                self.assertTrue(two.request("contacts", {}, new["token"])[1]["guild"])
                self.assertFalse(two.request("list", {}, new["token"])[1]["lobbies"])
                two.sql("PRAGMA user_version=9")
                two.db.commit()
            with self.assertRaises(ValueError):
                Directory(path)


class LocalHTTP(unittest.TestCase):
    server_key = None

    def setUp(self):
        self.server = Lab(server_key=self.server_key)
        self.thread = threading.Thread(target=self.server.serve_forever, args=(.03,))
        self.thread.start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.thread.join)
        self.addCleanup(self.server.shutdown)

    def post(self, path, body, token=None, **headers):
        if token:
            headers["Authorization"] = "Bearer " + token
        headers.setdefault("Content-Type", "application/json")
        raw = body if isinstance(body, bytes) else json.dumps(body).encode()
        with contextlib.closing(http.client.HTTPConnection(*self.server.server_address, timeout=5)) as client:
            client.request("POST", "/v1/" + path, raw, headers)
            reply = client.getresponse()
            self.assertEqual(reply.getheader("Cache-Control"), "no-store")
            return reply.status, json.loads(reply.read())

    def identity(self, index):
        status, account = self.post("register", {"name": f"Tester{index}", "version": VERSION})
        self.assertEqual(status, 200)
        return account["token"]


class Endpoint(LocalHTTP):
    def test_final_seat(self):
        a, b, *others = [self.identity(i) for i in range(10)]
        self.post("create", {"map": 21}, a)
        self.post("join", {"lobby": 1}, b)
        barrier = threading.Barrier(len(others))

        def competing(token):
            barrier.wait(timeout=10)
            return self.post("join", {"lobby": 1}, token)[0]

        with ThreadPoolExecutor(len(others)) as pool:
            codes = list(pool.map(competing, others))
        self.assertEqual(sorted(codes), [200] + [409] * 7)
        self.assertEqual(self.post("list", {}, a)[1]["lobbies"][0]["players"], 3)

    def test_same_nickname(self):
        with ThreadPoolExecutor(5) as pool:
            codes = list(pool.map(lambda _: self.post("register", {"name": "Only", "version": VERSION})[0], range(5)))
        self.assertEqual(sorted(codes), [200] + [409] * 4)

    def test_boundary_and_logs(self):
        self.assertEqual(self.server.server_address[0], "127.0.0.1")
        text = io.StringIO()
        with contextlib.redirect_stderr(text), contextlib.redirect_stdout(text):
            token = self.identity(1)
            self.assertEqual(self.post("create", {"pin": "918"}, token)[0], 200)
            listing = self.post("list", {}, token)[1]
            self.assertNotIn("pin", json.dumps(listing))
            self.assertEqual(self.post("list", {}, token, Host="example.invalid")[0], 403)
            self.assertEqual(self.post("list", {}, token, Origin="null")[0], 403)
            self.assertEqual(self.post("list", {}, token, **{"Content-Type": "text/plain"})[0], 415)
            self.assertEqual(self.post("list", b"x"*4097, token)[0], 413)
            for bad in (b"{", b'{"a":1,"a":2}', b"\xff", b"[]"):
                self.assertEqual(self.post("list", bad, token)[0], 400)
            with contextlib.closing(http.client.HTTPConnection(*self.server.server_address, timeout=5)) as client:
                client.request("GET", "/health")
                data = client.getresponse().read()
                self.assertEqual(json.loads(data)["sessions"], 1)
                for secret in (token.encode(), b"Tester1", b"918"):
                    self.assertFalse(secret in data)
        self.assertFalse(text.getvalue())


if __name__ == "__main__":
    unittest.main()
