"""C13 mission admission, receipt, restart and HTTP race coverage."""
import contextlib
import json
from pathlib import Path
import secrets
import sqlite3
import tempfile
import threading
import unittest
from concurrent.futures import ThreadPoolExecutor

from directory import Directory, migrate, VERSION, HANDOFF_TTL, MISSION_TTL, SESSION_TTL
from test_directory import LocalHTTP


class Mission(unittest.TestCase):
    def setUp(self):
        self.now = 1
        self.key = secrets.token_hex(32)
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name) / "fixture.sqlite"
        self.open()
        self.accounts = [self.call("", "register", name=f"Pilot{i}", version=VERSION) for i in range(4)]
        self.a, self.b, self.c, self.d = [a["token"] for a in self.accounts]

    def open(self):
        self.db = Directory(self.path, clock=lambda: self.now, server_key=self.key)
        self.addCleanup(self.db.close)

    def call(self, actor, route, status=200, **data):
        code, result = self.db.request(route, data, actor)
        self.assertEqual(code, status, result.get("error", "unexpected success"))
        return result

    def room(self, *players):
        lobby = self.call(players[0], "create", map=17, role=5)["lobby"]
        for player in players[1:]:
            self.call(player, "join", lobby=lobby, role=5)
        for player in players:
            self.call(player, "ready", lobby=lobby, ready=True)
        return lobby

    def start(self):
        return self.call(self.a, "start", lobby=self.room(self.a, self.b))

    def test_require_ready_and_correct_host(self):
        room = self.room(self.a)
        self.call(self.a, "start", 409, lobby=room)
        self.call(self.b, "join", lobby=room)
        self.call(self.a, "ready", 400, lobby=room, ready=1)
        self.call(self.c, "ready", 403, lobby=room, ready=True)
        self.call(self.a, "ready", 403, lobby=room+1, ready=True)
        self.call(self.b, "ready", lobby=room, ready=True)
        self.call(self.a, "start", 409, lobby=room)
        self.call(self.a, "ready", lobby=room, ready=True)
        self.call(self.b, "start", 403, lobby=room)
        self.call(self.a, "start", 403, lobby=room+1)
        self.call(self.b, "ready", lobby=room, ready=False)
        self.call(self.a, "start", 409, lobby=room)
        self.call(self.b, "ready", lobby=room, ready=True)
        self.call(self.b, "choose", role=4)
        self.assertFalse(any(m["ready"] for m in self.call(self.b, "room")["members"]))
        self.call(self.a, "start", 409, lobby=room)

    def test_locked_roster_and_unique_tickets(self):
        room = self.room(self.c, self.b, self.a)
        self.call(self.c, "leave")
        self.call(self.b, "start", 409, lobby=room)
        self.call(self.d, "join", lobby=room, role=1)
        actors = self.b, self.a, self.d
        for actor in actors:
            self.call(actor, "ready", lobby=room, ready=True)
        ref = self.call(self.b, "start", lobby=room)
        self.assertEqual(set(ref), {"mission", "lobby"})
        self.call(self.b, "choose", 404, role=0)
        self.call(self.a, "create", 409)
        self.call(self.c, "join", 404, lobby=room)
        self.assertFalse(self.call(self.c, "list")["lobbies"])
        ref_id = {"mission": ref["mission"]}
        self.call(self.c, "ticket", 403, **ref_id)
        self.call(self.c, "current", 404)
        self.call(self.b, "ticket", 400, id=1, **ref_id)
        credentials = [self.call(actor, "ticket", **ref_id) for actor in actors]
        self.assertEqual(len({cred["ticket"] for cred in credentials}), 3)
        response = self.call(self.key, "handoff", **ref)
        self.assertEqual((response["host"], response["map"]), (2, 17))
        self.assertEqual([x["role"] for x in response["members"]], [5, 5, 1])
        for actor, cred, uid, row in zip(actors, credentials, [2, 1, 4], response["members"], strict=True):
            self.assertEqual(self.call(actor, "current"), {**ref, "map": 17})
            self.assertEqual(self.call(actor, "ticket", **ref_id), cred)
            self.assertEqual(row, {**cred, "id": uid, "name": f"Pilot{uid-1}"})
            self.assertRegex(row["ticket"], r"^[a-f0-9]{32}$")
        health = json.dumps(self.call("", "health"))
        db_bytes = self.path.read_bytes()
        for value in (self.key, *[c["ticket"] for c in credentials], ref["mission"]):
            self.assertNotIn(value, health)
            self.assertNotIn(value.encode(), db_bytes)

    def test_server_authority_and_sequence(self):
        for bad in ("", "x"*64, "1"*63, "0"*128):
            with self.assertRaises(ValueError):
                Directory(server_key=bad)
        ref = self.start()
        self.call(self.key, "finish", 409, **ref, won=True, eligible=[1])
        self.call(self.key, "release", 409, **ref, id=1)
        for wrong in ("", self.a, self.b, secrets.token_hex(32), self.accounts[0]["key"]):
            self.call(wrong, "handoff", 403, **ref)
            self.call(wrong, "finish", 403, **ref, won=True, eligible=[1])
            self.call(wrong, "release", 403, **ref, id=1)
        self.call(self.key, "handoff", 404, mission=ref["mission"], lobby=ref["lobby"]+1)
        self.call(self.key, "handoff", **ref)
        self.call(self.key, "handoff", 409, **ref)
        self.call(self.key, "finish", 404, mission=ref["mission"], lobby=2, won=True, eligible=[1])
        self.call(self.key, "release", 403, **ref, id=3)
        self.call(self.key, "finish", 403, **ref, won=True, eligible=[1, 3])
        for ids in ([1, 1], [1, True], [0], [1.0], [2**31], ["1"], {}, None, [[1]]):
            self.call(self.key, "finish", 400, **ref, won=True, eligible=ids)
        self.call(self.key, "finish", 400, **ref, won=1, eligible=[1])
        self.call(self.key, "finish", 400, **ref, won=False, eligible=[1])
        self.call(self.a, "result", 409, mission=ref["mission"])
        self.call(self.key, "finish", **ref, won=False, eligible=[])
        self.assertFalse(self.call(self.a, "result", mission=ref["mission"])["reward"])
        self.call(self.key, "finish", 409, **ref, won=True, eligible=[1])

    def test_exhausted_observer_and_second_mission(self):
        first = self.start()
        self.call(self.key, "handoff", **first)
        self.call(self.key, "release", **first, id=1)
        self.call(self.a, "ticket", 403, mission=first["mission"])
        second = self.call(self.a, "start", lobby=self.room(self.a, self.d))
        self.call(self.key, "handoff", **second)
        self.call(self.key, "release", 403, **first, id=1)
        self.call(self.key, "finish", **first, won=True, eligible=[1])
        self.assertTrue(self.call(self.a, "result", mission=first["mission"])["reward"])
        self.assertFalse(self.call(self.b, "result", mission=first["mission"])["reward"])
        self.call(self.d, "result", 403, mission=first["mission"])
        self.call(self.a, "ticket", 404, mission=first["mission"])
        self.assertEqual(self.call(self.a, "current")["mission"], second["mission"])
        self.call(self.key, "finish", **second, won=True, eligible=[1, 4])
        self.assertTrue(self.call(self.a, "result", mission=second["mission"])["reward"])
        self.assertEqual(self.db.one("SELECT sum(reward) FROM results WHERE user=1"), 2)

    def test_forfeit_penalty_survives_relogin_and_finish(self):
        ref = self.start()
        self.call(self.key, "handoff", **ref)
        self.assertTrue(self.call(self.key, "forfeit", **ref, id=1)["ok"])
        self.call(self.a, "ticket", 403, mission=ref["mission"])
        self.call(self.a, "current", 404)
        self.call(self.key, "finish", 403, **ref, won=True, eligible=[1, 2])
        self.assertEqual(self.call(self.key, "finish", **ref, won=True, eligible=[2])["rewards"], 1)
        self.assertFalse(self.call(self.a, "result", mission=ref["mission"])["reward"])
        self.assertTrue(self.call(self.b, "result", mission=ref["mission"])["reward"])
        next_room = self.call(self.b, "create", pin="027")["lobby"]
        self.call(self.b, "invite", name="Pilot0")
        self.assertEqual(self.call(self.a, "join", 403, lobby=next_room)["error"], "penalty")
        self.call(self.a, "logout")
        new = self.call("", "login", key=self.accounts[0]["key"], version=VERSION)["token"]
        self.now += 179.99
        self.assertEqual(self.call(new, "create", 403)["error"], "penalty")
        self.assertEqual(self.call(new, "join", 403, lobby=next_room, pin="027")["error"], "penalty")
        self.now = 181  # Fixture starts at second 1.
        self.call(new, "join", lobby=next_room, pin="027")
        self.call(new, "leave")
        self.call(new, "create")

    def test_forfeit_wrong_origin_eliminated_and_retired_seat(self):
        ref = self.start()
        self.call(self.key, "forfeit", 409, **ref, id=1)
        self.call(self.key, "handoff", **ref)
        for token in ("", self.a, self.b, self.c):
            self.call(token, "forfeit", 403, **ref, id=1)
        self.call(self.key, "forfeit", 404, mission=ref["mission"], lobby=ref["lobby"]+1, id=1)
        self.call(self.key, "forfeit", 403, **ref, id=3)
        self.call(self.key, "forfeit", 400, **ref, id=True)
        self.call(self.key, "release", **ref, id=1)
        self.call(self.key, "forfeit", 403, **ref, id=1)
        self.call(self.a, "create")
        self.call(self.c, "create")
        self.call(self.key, "finish", **ref, won=True, eligible=[1, 2])
        self.call(self.key, "forfeit", 404, **ref, id=2)
        self.call(self.b, "create")
        self.assertTrue(self.call(self.a, "result", mission=ref["mission"])["reward"])

    def test_no_extension_or_restored_reward_after_penalty(self):
        ref = self.start()
        self.call(self.key, "handoff", **ref)
        self.call(self.key, "forfeit", **ref, id=1)
        self.now += 120
        self.call(self.key, "forfeit", 403, **ref, id=1)
        self.call(self.key, "release", 403, **ref, id=1)
        self.now += 60
        next_run = self.call(self.a, "start", lobby=self.room(self.a, self.d))
        self.call(self.key, "handoff", **next_run)
        self.call(self.key, "forfeit", 403, **ref, id=1)
        self.call(self.key, "finish", 403, **ref, won=True, eligible=[1, 2])
        self.call(self.key, "finish", **ref, won=True, eligible=[2])
        self.call(self.key, "finish", **next_run, won=True, eligible=[1, 4])
        self.assertFalse(self.call(self.a, "result", mission=ref["mission"])["reward"])
        self.assertTrue(self.call(self.a, "result", mission=next_run["mission"])["reward"])

    def test_deadlines_and_relogin(self):
        ref = self.start()
        self.now += HANDOFF_TTL
        self.call(self.key, "handoff", 404, **ref)
        ref = self.start()
        self.call(self.key, "handoff", **ref)
        self.now += SESSION_TTL
        self.call(self.a, "current", 401)
        new = self.call("", "login", key=self.accounts[0]["key"], version=VERSION)["token"]
        self.call(new, "create", 409)
        self.call(new, "ticket", mission=ref["mission"])
        self.now += MISSION_TTL - SESSION_TTL
        self.call(self.key, "finish", 404, **ref, won=True, eligible=[1])
        new = self.call("", "login", key=self.accounts[0]["key"], version=VERSION)["token"]
        self.call(new, "create")

    def test_erasure_removes_pending_and_completed_entitlements(self):
        stale = self.start()
        self.call(self.b, "delete", key=self.accounts[1]["key"])
        self.call(self.key, "handoff", 404, **stale)
        ref = self.call(self.a, "start", lobby=self.room(self.a, self.c))
        self.call(self.key, "handoff", **ref)
        self.call(self.c, "delete", key=self.accounts[2]["key"])
        response = self.call(self.key, "finish", **ref, won=True, eligible=[1, 3])
        self.assertEqual(response["rewards"], 1)
        self.call(self.a, "delete", key=self.accounts[0]["key"])
        new = self.call("", "register", version=VERSION, name="Pilot0")["token"]
        self.call(new, "result", 403, mission=ref["mission"])
        retry = self.call(self.key, "finish", **ref, won=True, eligible=[1, 3])
        self.assertEqual(retry, {**response, "duplicate": True})
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 0)

    def test_persistent_replay_and_rollback(self):
        ref = self.start()
        self.call(self.key, "handoff", **ref)
        self.call(self.key, "finish", **ref, won=True, eligible=[1, 2])
        self.db.close()
        self.key = secrets.token_hex(32)
        self.open()
        self.assertTrue(self.call(self.key, "finish", **ref, won=True, eligible=[2, 1])["duplicate"])
        self.call(self.key, "finish", 409, **ref, won=True, eligible=[1])
        with self.assertRaises(ValueError):
            migrate(self.db.db, 2)
        self.assertEqual(self.db.one("PRAGMA user_version"), 3)
        new = self.call("", "login", key=self.accounts[0]["key"], version=VERSION)["token"]
        self.assertTrue(self.call(new, "result", mission=ref["mission"])["reward"])
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 2)
        self.assertEqual(self.db.sql("PRAGMA foreign_key_check").fetchall(), [])

    def test_receipt_write_is_atomic(self):
        ref = self.start()
        self.call(self.key, "handoff", **ref)
        self.db.sql("""CREATE TEMP TRIGGER fail_second BEFORE INSERT ON results
                       WHEN NEW.user=2 BEGIN SELECT RAISE(ABORT, 'fixture'); END""")
        with self.assertRaises(sqlite3.IntegrityError):
            self.db.request("finish", {**ref, "won": True, "eligible": [1, 2]}, self.key)
        self.assertEqual(self.db.one("SELECT count(*) FROM outcomes"), 0)
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 0)
        self.db.sql("DROP TRIGGER fail_second")
        self.assertEqual(self.call(self.a, "current")["mission"], ref["mission"])
        self.assertFalse(self.call(self.key, "finish", **ref, won=True, eligible=[1, 2])["duplicate"])
        self.assertEqual(self.db.one("SELECT sum(reward) FROM results"), 2)

    def test_repeated_maps_get_independent_receipts(self):
        seen = set()
        for level in (*range(1, 16), *range(17, 22)):
            for attempt in range(2):
                group = [self.a, self.b] if not attempt else [self.b, self.c, self.a]
                lobby = self.call(group[0], "create", map=level)["lobby"]
                for player in group[1:]:
                    self.call(player, "join", lobby=lobby)
                for player in group:
                    self.call(player, "ready", lobby=lobby, ready=True)
                ref = self.call(group[0], "start", lobby=lobby)
                self.assertNotIn(ref["mission"], seen)
                seen.add(ref["mission"])
                roster = self.call(self.key, "handoff", **ref)
                self.assertEqual(level, roster["map"])
                ids = [row["id"] for row in roster["members"]]
                self.assertEqual(self.call(self.key, "finish", **ref, won=True, eligible=ids)["rewards"], len(group))
                for player in group:
                    result = self.call(player, "result", mission=ref["mission"])
                    self.assertTrue(result["reward"])
                    self.assertEqual(result["map"], level)
        self.assertEqual(len(seen), 40)
        self.assertEqual(self.db.one("SELECT sum(reward) FROM results"), 100)

    def test_upgrade_v2_and_fail_closed_without_key(self):
        with contextlib.closing(sqlite3.connect(":memory:")) as db:
            migrate(db, 2)
            db.execute("INSERT INTO accounts VALUES(1,'Old','old',?)", (b"example",))
            db.commit()
            migrate(db)
            migrate(db, 2)
            self.assertEqual(db.execute("SELECT name FROM accounts").fetchone()[0], "Old")
        self.db.close()
        self.db = Directory(self.path)
        self.addCleanup(self.db.close)
        self.a, self.b = [self.call("", "login", key=x["key"], version=VERSION)["token"] for x in self.accounts[:2]]
        lobby = self.room(self.a, self.b)
        self.call(self.a, "start", 503, lobby=lobby)
        self.call(self.key, "handoff", 403, lobby=lobby, mission="1"*32)
        self.assertEqual(len(self.call(self.a, "room")["members"]), 2)


class HandoffHTTP(LocalHTTP):
    def setUp(self):
        self.server_key = secrets.token_hex(32).upper()
        super().setUp()

    def test_simultaneous_start_claim_and_receipt(self):
        a, b = self.identity(1), self.identity(2)
        self.assertEqual(self.post("create", {}, a)[0], 200)
        room = {"lobby": 1}
        self.assertEqual(self.post("join", room, b)[0], 200)
        for actor in a, b:
            self.assertEqual(self.post("ready", {**room, "ready": True}, actor)[0], 200)

        def compete(path, payload, token, good, bad):
            barrier = threading.Barrier(8)

            def race(_):
                barrier.wait(timeout=10)
                return self.post(path, payload, token)

            with ThreadPoolExecutor(8) as pool:
                rows = list(pool.map(race, range(8)))
            self.assertEqual(sorted(s for s, _ in rows), sorted([200] * good + [bad] * (8-good)))
            return [d for s, d in rows if s == 200]

        ref, = compete("start", room, a, 1, 403)
        self.assertEqual(self.post("handoff", ref, a)[0], 403)
        roster, = compete("handoff", ref, self.server_key, 1, 409)
        self.assertEqual(roster["members"][1]["ticket"],
                         self.post("ticket", {"mission": ref["mission"]}, b)[1]["ticket"])
        results = compete("finish", {**ref, "won": True, "eligible": [2]}, self.server_key, 8, 409)
        self.assertEqual(sum(not row["duplicate"] for row in results), 1)
        self.assertEqual(self.server.directory.one("SELECT sum(reward) FROM results"), 1)


if __name__ == "__main__":
    unittest.main()
