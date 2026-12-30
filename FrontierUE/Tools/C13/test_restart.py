"""C13 crash and restart tests. Fresh temporary SQLite, localhost only, no game profiles."""
import contextlib
import http.client
import json
import os
from pathlib import Path
import secrets
import sqlite3
import subprocess
import sys
import tempfile
import threading
import unittest
from concurrent.futures import ThreadPoolExecutor

from directory import Directory, migrate, VERSION, HANDOFF_TTL, MISSION_TTL, SESSION_TTL, PENALTY_TTL
from server import ADDRESS


class Fixture(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.path = Path(self.temp.name) / "restart.sqlite"
        self.key = secrets.token_hex(32)
        self.claim = secrets.token_hex(16)
        self.open()
        self.users = [self.call("", "register", name=f"Local{x}", version=VERSION) for x in range(4)]
        self.a, self.b, self.c, self.d = [p["token"] for p in self.users]

    def start(self, *players):
        group = players or (self.a, self.b)
        lobby = self.call(group[0], "create", map=21, role=2)["lobby"]
        for p in group[1:]:
            self.call(p, "join", lobby=lobby, role=4)
        for p in group:
            self.call(p, "ready", lobby=lobby, ready=True)
        return self.call(group[0], "start", lobby=lobby)

    def call(self, actor, route, expected=200, **payload):
        status, response = self.request(actor, route, payload)
        self.assertEqual(status, expected, (route, response.get("error")))
        return response

    def no_credentials(self, *items):
        raw = self.path.read_bytes()
        secrets_to_check = [self.key, self.claim, *items]
        for u in self.users:
            secrets_to_check.extend((u["key"], u["token"]))
        self.assertFalse(any(value.encode("ascii") in raw for value in secrets_to_check))


class Recovery(Fixture):
    now = 100

    def open(self):
        self.db = Directory(self.path, clock=lambda: self.now, server_key=self.key)
        self.addCleanup(self.db.close)

    def request(self, actor, route, data):
        return self.db.request(route, data, actor)

    def restart(self):
        self.db.close()
        self.open()

    def test_recover_uncommitted_receipt(self):
        # The child process exits inside SQLite after one player row has
        # been inserted and before the enclosing transaction commits. The
        # crash hook exists only in this test process, never in the server.
        body = {**self.start(), "claim": self.claim}
        before = self.call(self.key, "handoff", **body)
        self.db.close()
        crash_code = """
import json, os, sys
from directory import Directory
path, key, now, body = json.load(sys.stdin)
catalog = Directory(path, server_key=key, clock=lambda: now)
catalog.db.create_function("interrupt_write", 0, lambda: os._exit(73))
catalog.sql('''CREATE TEMP TRIGGER qa_after_one AFTER INSERT ON results
    BEGIN SELECT interrupt_write(); END''')
catalog.request("finish", body, key)
"""
        receipt = {**body, "won": True, "eligible": [1, 2]}
        process = subprocess.run([sys.executable, "-B", "-E", "-s", "-c", crash_code],
                                 cwd=Path(__file__).resolve().parent, timeout=15,
                                 creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
                                 input=json.dumps([str(self.path), self.key, self.now, receipt]).encode())
        self.assertEqual(process.returncode, 73)
        self.open()
        self.assertEqual(self.db.one("PRAGMA integrity_check"), "ok")
        self.assertEqual(self.db.one("SELECT count(*) FROM outcomes"), 0)
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 0)
        self.assertEqual(self.call(self.key, "handoff", **body), before)
        self.assertFalse(self.call(self.key, "finish", **receipt)["duplicate"])
        self.restart()
        self.assertTrue(self.call(self.key, "finish", **receipt)["duplicate"])
        self.assertEqual(self.db.one("SELECT sum(reward) FROM results"), 2)

    def test_damaged_assignment_refuses_recovered_tickets(self):
        ref = {**self.start(), "claim": self.claim}
        self.call(self.key, "handoff", **ref)
        with self.db.db:
            self.db.sql("UPDATE roster SET ticket=? WHERE user=2", (secrets.token_bytes(32),))
        self.restart()
        self.call(self.b, "ticket", 503, mission=ref["mission"])
        self.call(self.key, "handoff", 503, **ref)
        with self.db.db:
            self.db.sql("UPDATE missions SET nonce=?", (secrets.token_bytes(32),))
        self.restart()
        self.call(self.a, "current", 503)
        self.call(self.key, "finish", 503, **ref, won=True, eligible=[1, 2])

    def test_key_rotation_after_expiry(self):
        ref = {**self.start(), "claim": self.claim}
        self.call(self.key, "handoff", **ref)
        self.call(self.key, "forfeit", **ref, id=1)
        self.now += MISSION_TTL
        self.key = secrets.token_hex(32)
        self.restart()
        self.call(self.a, "list", 401)
        self.call(self.key, "handoff", 404, **ref)
        token = self.call("", "login", key=self.users[0]["key"], version=VERSION)["token"]
        self.call(token, "create")

    def test_second_writer_cannot_reset_database(self):
        handoff = {**self.start(), "claim": self.claim}
        roster = self.call(self.key, "handoff", **handoff)
        with contextlib.closing(sqlite3.connect(self.path, timeout=0)) as rival:
            with self.assertRaisesRegex(sqlite3.OperationalError, "locked"):
                rival.execute("BEGIN IMMEDIATE")
        self.restart()
        self.assertEqual(self.call(self.key, "handoff", **handoff), roster)

    def test_restart_expiry_cancels_stale_session_but_allows_relogin(self):
        ref = self.start()
        self.call(self.key, "handoff", **ref, claim=self.claim)
        ticket = self.call(self.a, "ticket", mission=ref["mission"])
        self.now += SESSION_TTL
        self.restart()
        self.call(self.a, "ticket", 401, mission=ref["mission"])
        new_token = self.call("", "login", key=self.users[0]["key"], version=VERSION)["token"]
        self.assertEqual(self.call(new_token, "ticket", mission=ref["mission"]), ticket)
        self.call(new_token, "logout")
        self.restart()
        self.call(new_token, "ticket", 401, mission=ref["mission"])

    def test_legacy_and_conflicting_claims(self):
        ref = self.start()
        self.call(self.a, "handoff", 403, **ref, claim=self.claim)
        for bad in (None, 42, False, [], "", "a"*31, "A"*32, "w"*32, "0"*33):
            self.call(self.key, "handoff", 400, **ref, claim=bad)
        self.call(self.key, "handoff", **ref)
        self.restart()
        self.call(self.key, "handoff", 409, **ref)
        self.call(self.key, "handoff", 409, **ref, claim=self.claim)
        self.call(self.key, "finish", 403, **ref, claim=self.claim, won=False, eligible=[])
        self.call(self.key, "finish", **ref, won=False, eligible=[])
        self.call(self.key, "handoff", 409, **ref, claim=self.claim)

    def test_immutable_claims_and_receipt_after_restart(self):
        ref = self.start()
        other = self.start(self.c, self.d)
        body = {**ref, "claim": self.claim}
        roster = self.call(self.key, "handoff", **body)
        self.restart()
        self.assertEqual(self.call(self.key, "handoff", **body), roster)
        self.call(self.key, "handoff", 409, **ref)
        self.call(self.key, "handoff", 409, **other, claim=self.claim)
        wrong = secrets.token_hex(16)
        self.call(self.key, "handoff", 409, **ref, claim=wrong)
        for payload in (ref, {**ref, "claim": wrong}):
            self.call(self.key, "release", 403, **payload, id=1)
            self.call(self.key, "forfeit", 403, **payload, id=1)
            self.call(self.key, "finish", 403, **payload, won=False, eligible=[])
        self.call(self.key, "finish", **body, won=True, eligible=[1, 2])
        self.restart()
        self.call(self.key, "handoff", 409, **other, claim=self.claim)
        self.call(self.key, "handoff", 409, **ref, claim=wrong)
        self.call(self.key, "handoff", 404, **ref)
        self.call(self.key, "finish", 403, **ref, won=True, eligible=[1, 2])
        self.call(self.key, "finish", 409, **body, won=False, eligible=[])
        self.assertEqual(self.call(self.key, "handoff", **body),
                         {**ref, "map": 21, "finished": True, "won": True, "rewards": 2})
        self.assertTrue(self.call(self.key, "finish", **body, won=True, eligible=[2, 1])["duplicate"])
        self.assertEqual(self.db.one("SELECT count(*) FROM outcomes"), 1)
        self.assertEqual(self.db.one("SELECT sum(reward) FROM results"), 2)

    def test_erased_member_cannot_resume(self):
        ref = self.start()
        body = {**ref, "claim": self.claim}
        self.call(self.key, "handoff", **body)
        self.call(self.a, "delete", key=self.users[0]["key"])
        self.restart()
        fresh = self.call("", "register", name="Local0", version=VERSION)["token"]
        self.call(fresh, "ticket", 403, mission=ref["mission"])
        self.call(self.key, "release", 403, **body, id=1)
        rows = self.call(self.key, "handoff", **body)["members"]
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0]["name"], "")
        self.assertIsNone(rows[0]["ticket"])
        self.assertEqual(self.call(self.key, "finish", **body, won=True, eligible=[1, 2])["rewards"], 1)
        self.call(fresh, "result", 403, mission=ref["mission"])

    def test_persistent_session_pin_budget_and_ready(self):
        room = self.call(self.a, "create", map=2, pin="012")["lobby"]
        self.call(self.b, "join", lobby=room, pin="012")
        self.call(self.a, "ready", lobby=room, ready=True)
        for _ in range(3):
            self.call(self.c, "join", 403, lobby=room, pin="999")
        self.restart()
        self.assertTrue(self.call(self.b, "room")["members"][0]["ready"])
        self.call(self.c, "join", 429, lobby=room, pin="012")
        self.call(self.d, "join", lobby=room, pin="012")
        self.now += SESSION_TTL
        self.restart()
        self.call(self.a, "list", 401)
        self.assertEqual(self.call("", "health")["lobbies"], 0)

    def test_initial_handoff_and_mission_ttl_count_downtime(self):
        ref = self.start()
        self.now += HANDOFF_TTL
        self.restart()
        self.call(self.key, "handoff", 404, **ref, claim=self.claim)
        body = {**self.start(), "claim": self.claim}
        self.call(self.key, "handoff", **body)
        self.now += MISSION_TTL - 1
        self.restart()
        self.call(self.key, "handoff", **body)
        self.now += 1
        self.restart()
        self.call(self.key, "handoff", 404, **body)
        self.call(self.key, "finish", 404, **body, won=True, eligible=[1, 2])
        self.assertFalse(self.db.one("SELECT count(*) FROM results"))

    def test_penalty_expiry_and_second_lobby_survive(self):
        ref = {**self.start(self.a, self.b, self.c), "claim": self.claim}
        self.call(self.key, "handoff", **ref)
        self.call(self.key, "forfeit", **ref, id=1)
        self.call(self.key, "release", **ref, id=2)
        second = self.start(self.d, self.b)
        self.call(self.key, "handoff", **second, claim=secrets.token_hex(16))
        self.now += PENALTY_TTL - 1
        self.restart()
        self.call(self.a, "create", 403)
        self.call(self.key, "forfeit", **ref, id=1)
        self.call(self.key, "release", **ref, id=2)
        self.call(self.key, "forfeit", 403, **ref, id=2)
        self.call(self.key, "release", 403, **ref, id=1)
        self.now += 1
        self.restart()
        self.call(self.a, "create")
        self.call(self.key, "finish", 403, **ref, won=True, eligible=[1, 2, 3])
        self.call(self.key, "finish", **ref, won=True, eligible=[2, 3])
        self.assertTrue(self.call(self.b, "result", mission=ref["mission"])["reward"])
        self.assertFalse(self.call(self.a, "result", mission=ref["mission"])["reward"])
        self.assertEqual(self.call(self.b, "current")["mission"], second["mission"])

    def test_wrong_key_and_incompatible_schema_do_not_drop_active_roster(self):
        ref = {**self.start(), "claim": self.claim}
        roster = self.call(self.key, "handoff", **ref)
        with self.assertRaises(ValueError):
            migrate(self.db.db, 3)
        self.db.close()
        for bad in (None, secrets.token_hex(32)):
            with self.assertRaises(ValueError):
                Directory(self.path, server_key=bad, clock=lambda: self.now)
        self.open()
        self.assertEqual(self.call(self.key, "handoff", **ref), roster)
        self.assertEqual(self.db.one("PRAGMA user_version"), 4)
        self.assertEqual(self.db.sql("PRAGMA foreign_key_check").fetchall(), [])

    def test_upgrade_v3_receipt_and_safe_downgrade(self):
        with contextlib.closing(sqlite3.connect(":memory:")) as db:
            migrate(db, 3)
            db.execute("INSERT INTO outcomes VALUES(?,?,?,?,?,?)", ("m", 1, 2, 1, b"old", 2))
            db.commit()
            migrate(db)
            self.assertEqual(db.execute("SELECT rewards,claim FROM outcomes").fetchone(), (2, None))
            migrate(db, 3)
            self.assertEqual(db.execute("SELECT rewards FROM outcomes").fetchone(), (2,))

    def test_racing_claims_after_restart(self):
        ref = self.start()
        self.restart()
        barrier = threading.Barrier(8)
        claims = [secrets.token_hex(16) for _ in range(8)]

        def compete(claim):
            barrier.wait(timeout=10)
            status = self.request(self.key, "handoff", {**ref, "claim": claim})[0]
            return status

        with ThreadPoolExecutor(8) as pool:
            codes = list(pool.map(compete, claims))
        self.assertEqual(sorted(codes), [200] + [409]*7)
        winner = claims[codes.index(200)]
        self.restart()
        self.call(self.key, "handoff", **ref, claim=winner)


class ProcessCrash(Fixture):
    # Simulate termination of the actual directory, not just close/reopen().
    def open(self):
        command = [sys.executable, "-B", "-E", "-s", "-u", str(Path(__file__).with_name("server.py").resolve()),
                   "--port", "0", "--database", str(self.path)]
        self.proc = subprocess.Popen(command, env={**os.environ, "FRONTIER_C13_SERVER_KEY": self.key},
                                     stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                     creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        self.addCleanup(self.stop, self.proc)
        with ThreadPoolExecutor(1) as pool:
            try:
                line = pool.submit(self.proc.stdout.readline).result(timeout=15).decode("ascii").strip()
            except TimeoutError:
                self.proc.kill()
                raise
        self.assertRegex(line, "^PORT=[0-9]+$")
        self.port = int(line.split("=")[1])

    @staticmethod
    def stop(proc):
        if proc.poll() is None:
            proc.kill()
        proc.wait(timeout=10)
        proc.stdout.close()
        proc.stderr.close()

    def crash(self):
        self.stop(self.proc)
        self.open()

    def request(self, actor, route, data):
        headers = {"Content-Type": "application/json"}
        if actor:
            headers["Authorization"] = "Bearer " + actor
        with contextlib.closing(http.client.HTTPConnection(ADDRESS, self.port, timeout=5)) as client:
            client.request("POST", "/v1/" + route, json.dumps(data).encode(), headers)
            reply = client.getresponse()
            return reply.status, json.loads(reply.read())

    def drop_ack(self, route, data):
        headers = {"Content-Type": "application/json", "Authorization": "Bearer " + self.key}
        with contextlib.closing(http.client.HTTPConnection(ADDRESS, self.port, timeout=5)) as client:
            client.request("POST", "/v1/" + route, json.dumps(data).encode(), headers)
            # Receiving only the HTTP status ensures the commit completed.
            # Discard the roster or finish receipt without consuming the body.
            with client.getresponse() as reply:
                self.assertEqual(reply.status, 200)

    def test_concurrent_retries_on_replacement_service(self):
        body = {**self.start(), "claim": self.claim}
        self.drop_ack("handoff", body)
        self.crash()

        def race(route, payload):
            barrier = threading.Barrier(8)

            def send(_):
                barrier.wait(timeout=10)
                return self.call(self.key, route, **payload)
            with ThreadPoolExecutor(8) as pool:
                return list(pool.map(send, range(8)))

        rosters = race("handoff", body)
        self.assertTrue(all(r == rosters[0] for r in rosters))
        self.assertEqual(race("release", {**body, "id": 2}), [{"ok": True}]*8)
        self.assertEqual(race("forfeit", {**body, "id": 1}), [{"ok": True}]*8)
        receipts = race("finish", {**body, "won": True, "eligible": [2]})
        self.assertEqual(sum(r["duplicate"] for r in receipts), 7)
        self.assertTrue(all(r["rewards"] == 1 for r in receipts))
        self.crash()
        self.call(self.a, "create", 403)
        self.assertTrue(self.call(self.b, "result", mission=body["mission"])["reward"])
        self.assertFalse(self.call(self.a, "result", mission=body["mission"])["reward"])

    def test_kill_with_lost_receipts(self):
        ref = self.start(self.a, self.b, self.c)
        personal = {"mission": ref["mission"]}
        tickets = [self.call(t, "ticket", **personal)["ticket"] for t in (self.a, self.b, self.c)]
        self.crash()
        body = {**ref, "claim": self.claim}
        self.drop_ack("handoff", body)
        self.crash()
        self.call(self.key, "handoff", 409, **ref)
        self.call(self.key, "handoff", 409, **ref, claim=secrets.token_hex(16))
        self.call(self.a, "handoff", 403, **body)
        recovered = self.call(self.key, "handoff", **body)
        self.assertEqual([x["ticket"] for x in recovered["members"]], tickets)
        self.assertEqual([x["role"] for x in recovered["members"]], [2, 4, 4])
        self.assertEqual(self.call(self.c, "ticket", **personal)["ticket"], tickets[2])
        self.no_credentials(*tickets, ref["mission"])
        self.drop_ack("forfeit", {**body, "id": 1})
        self.drop_ack("release", {**body, "id": 2})
        self.call(self.b, "create", map=3)
        self.crash()
        self.call(self.a, "create", 403)
        self.call(self.key, "forfeit", **body, id=1)
        self.call(self.key, "release", **body, id=2)
        self.call(self.key, "release", 403, **body, id=1)
        seats = self.call(self.key, "handoff", **body)["members"]
        self.assertEqual([r["ticket"] for r in seats], [None, None, tickets[2]])
        self.assertEqual([r["forfeited"] for r in seats[:2]], [True, False])
        self.call(self.key, "finish", 403, **body, won=True, eligible=[1, 2, 3])
        self.drop_ack("finish", {**body, "won": True, "eligible": [2, 3]})
        self.crash()
        self.assertTrue(self.call(self.key, "handoff", **body)["finished"])
        self.assertTrue(self.call(self.key, "finish", **body, won=True, eligible=[3, 2])["duplicate"])
        self.call(self.key, "finish", 409, **body, won=False, eligible=[])
        self.call(self.a, "create", 403)
        self.call(self.c, "ticket", 404, **personal)
        self.call(self.d, "result", 403, **personal)
        self.assertEqual([self.call(t, "result", **personal)["reward"] for t in (self.a, self.b, self.c)],
                         [False, True, True])
        self.assertEqual(len(self.call(self.b, "room")["members"]), 1)
        self.no_credentials(*tickets)
        self.stop(self.proc)
        with contextlib.closing(sqlite3.connect(self.path)) as db:
            self.assertEqual(db.execute("PRAGMA integrity_check").fetchone(), ("ok",))
            self.assertEqual(db.execute("SELECT count(*) FROM outcomes").fetchone(), (1,))
            self.assertEqual(db.execute("SELECT sum(reward) FROM results").fetchone(), (2,))


if __name__ == "__main__":
    unittest.main()
