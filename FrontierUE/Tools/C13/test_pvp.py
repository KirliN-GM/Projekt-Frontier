"""C13 PvP lab tests. Only synthetic profiles, loopback and disposable SQLite."""
import contextlib
import json
import secrets
import sqlite3
import tempfile
import threading
import unittest
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from unittest.mock import patch

from directory import (Directory, VERSION, HANDOFF_TTL, INVITE_TTL, MISSION_TTL, SESSION_TTL,
                       REMATCH_DELAY, PENALTY_TTL, migrate)
from test_directory import LocalHTTP


class Parties(unittest.TestCase):
    def setUp(self):
        self.now = 700000
        self.key = secrets.token_hex(32)
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name) / "pvp.sqlite"
        self.open()
        self.players = []

    def open(self):
        self.db = Directory(self.path, clock=lambda: self.now, server_key=self.key)
        self.addCleanup(self.db.close)

    def call(self, player, action, status=200, **body):
        token = player["token"] if isinstance(player, dict) else player
        code, result = self.db.request(action, body, token)
        self.assertEqual(code, status, (action, result.get("error", "unexpected success")))
        return result

    def register(self):
        name = f"Pilot{len(self.players)}"
        player = self.call("", "register", version=VERSION, name=name)
        player["name"] = name
        self.players.append(player)
        return player

    def party(self, size, mode=0):
        group = [self.register() for _ in range(size)]
        host = group[0]
        room = self.call(host, "pvp-create", size=size, mode=mode, role=2)["lobby"]
        for player in group[1:]:
            self.call(host, "invite", name=player["name"].upper())
            self.call(player, "join", lobby=room, role=2)
        return group

    def party_ref(self, player):
        state = self.call(player, "pvp-state")
        return {"lobby": state["lobby"], "epoch": state["epoch"]}

    def queue(self, group):
        ref = self.party_ref(group[0])
        for player in group:
            state = self.call(player, "pvp-continue", **ref)
        return state

    def handoff(self, player):
        current = self.call(player, "current")
        ref = {"lobby": current["lobby"], "mission": current["mission"], "claim": secrets.token_hex(16)}
        return ref, self.call(self.key, "handoff", **ref)

    def test_formats_and_stable_consent(self):
        for size in (1, 3, 5):
            for mode in range(5):
                left, right = self.party(size, mode), self.party(size, 0)
                old = self.party_ref(left[0])
                self.assertEqual(self.queue(left)["state"], "queued")
                self.assertEqual(self.queue(right)["state"], "matched")
                ref, match = self.handoff(left[0])
                self.assertIn(match["map"], range(1, 31))
                self.assertIn(match["mode"], [mode] if mode else range(1, 5))
                self.assertEqual(match["size"], size)
                self.assertEqual(len(match["members"]), 2*size)
                self.assertEqual(len({m["ticket"] for m in match["members"]}), 2*size)
                for side, group in enumerate((left, right)):
                    for i, player in enumerate(group):
                        member = match["members"][2*i+side]
                        self.assertEqual((member["id"], member["role"], member["team"]), (player["id"], 2, side))
                        state = self.call(player, "pvp-state")
                        self.assertEqual(state["match"]["mission"], ref["mission"])
                        self.assertEqual(state["match"]["team"], side)
                        ticket = self.call(player, "ticket", mission=ref["mission"])
                        self.assertEqual(ticket["ticket"], member["ticket"])
                        self.assertNotIn("ticket", json.dumps(state))
                self.assertEqual(self.call(self.key, "pvp-finish", winner=1, **ref)["rewards"], 2*size)
                for side, group in enumerate((left, right)):
                    state = self.call(group[0], "pvp-state")
                    self.assertEqual(state["last_map"], match["map"])
                    self.assertEqual(state["state"], "party")
                    self.assertFalse(any(m["ready"] for m in state["members"]))
                    self.assertEqual([m["name"] for m in state["members"]], [p["name"] for p in group])
                    for player in group:
                        result = self.call(player, "result", mission=ref["mission"])
                        self.assertTrue(result["reward"])
                        self.assertEqual(result["won"], side == 1)
                        self.assertEqual(result["team"], side)
                self.call(left[0], "pvp-continue", 409, **old)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_outcomes"), 15)
        self.assertEqual(self.db.one("SELECT sum(reward) FROM results"), 90)
        self.assertEqual(self.db.sql("PRAGMA foreign_key_check").fetchall(), [])

    def test_every_format_and_filter_pair(self):
        # Exercise the actual matching SQL rather than a second mode table.
        with contextlib.closing(Directory(server_key=self.key, clock=lambda: self.now)) as volatile:
            with patch.object(self, "db", volatile):
                for size in (1, 3, 5):
                    a, b = self.party(size), self.party(size)
                    for left in range(5):
                        for right in range(5):
                            self.call(a[0], "pvp-mode", **self.party_ref(a[0]), mode=left)
                            self.call(b[0], "pvp-mode", **self.party_ref(b[0]), mode=right)
                            self.queue(a)
                            self.queue(b)
                            self.now += REMATCH_DELAY
                            state = self.call(a[0], "pvp-state")
                            if left and right and left != right:
                                self.assertEqual(state["state"], "queued")
                                for side in (a, b):
                                    self.call(side[0], "pvp-ready", **self.party_ref(side[0]), ready=False)
                            else:
                                self.assertEqual(state["state"], "matched")
                                ref, details = self.handoff(a[0])
                                expected = left or right
                                self.assertIn(details["mode"], [expected] if expected else range(1, 5))
                                self.call(self.key, "pvp-finish", **ref, winner=2)
                self.assertEqual(volatile.one("SELECT count(*) FROM pvp_outcomes"), 39)
                self.assertEqual(volatile.one("SELECT count(*) FROM pvp_queue"), 0)

    def test_30_consecutive_arenas_with_same_roster(self):
        a, b = self.party(1, 3), self.party(1, 3)
        seen = set()
        for level in range(1, 31):
            def choose(values):
                self.assertEqual(set(values), set(range(1, 31)) - {level-1})
                return level
            with patch("directory.secrets.choice", side_effect=choose):
                self.queue(a)
                self.queue(b)
                self.now += REMATCH_DELAY
                self.assertEqual(self.call(b[0], "pvp-state")["state"], "matched")
            ref, match = self.handoff(a[0])
            self.assertNotIn(match["mission"], seen)
            seen.add(match["mission"])
            self.assertEqual(match["map"], level)
            self.call(self.key, "pvp-finish", **ref, winner=1)
        self.assertEqual(len(seen), 30)
        self.assertEqual(self.db.one("SELECT count(DISTINCT map) FROM outcomes"), 30)
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 60)

    def test_new_opponents_and_two_map_exclusions(self):
        a, b, c, d = [self.party(3) for _ in range(4)]
        with patch("directory.secrets.choice", side_effect=lambda values: values[0]):
            self.queue(a)
            self.queue(b)
            ref, one = self.handoff(a[0])
            self.call(self.key, "pvp-finish", winner=0, **ref)
        with patch("directory.secrets.choice", side_effect=lambda values: values[-1]):
            self.queue(c)
            self.queue(d)
            ref, two = self.handoff(d[0])
            self.call(self.key, "pvp-finish", winner=1, **ref)
        self.assertEqual((one["map"], two["map"]), (1, 30))
        self.assertEqual((one["mode"], two["mode"]), (1, 4))
        for group in (a, b):
            self.assertEqual(self.queue(group)["state"], "queued")
        self.assertEqual(self.queue(c)["state"], "matched")
        self.assertEqual(self.queue(d)["state"], "matched")
        for group, opponent in ((a, c), (b, d)):
            ref, fresh = self.handoff(group[1])
            self.assertNotIn(fresh["map"], (one["map"], two["map"]))
            self.assertEqual([m["name"] for m in fresh["members"][::2]], [p["name"] for p in group])
            self.assertEqual([m["name"] for m in fresh["members"][1::2]], [p["name"] for p in opponent])
            self.assertEqual(self.call(self.key, "pvp-finish", winner=2, **ref)["rewards"], 6)
            result = self.call(opponent[0], "result", mission=ref["mission"])
            self.assertFalse(result["won"])
            self.assertEqual(result["winner"], 2)

    def test_compatibility_wildcard_and_delayed_rematch(self):
        a, b, c, d = self.party(1, 2), self.party(1, 3), self.party(3, 2), self.party(1, 0)
        for group in (a, b, c):
            self.assertEqual(self.queue(group)["state"], "queued")
        self.assertEqual(self.queue(d)["match"]["mode"], 2)
        ref, first = self.handoff(a[0])
        self.call(self.key, "pvp-finish", winner=0, **ref)
        self.assertEqual(self.queue(a)["state"], "queued")
        self.assertEqual(self.queue(d)["match"]["mode"], 3)
        ref, _ = self.handoff(b[0])
        self.call(self.key, "pvp-finish", winner=0, **ref)
        self.call(a[0], "pvp-ready", **self.party_ref(a[0]), ready=False)
        self.queue(b)
        self.now += REMATCH_DELAY
        self.assertEqual(self.queue(d)["state"], "queued")
        self.now += REMATCH_DELAY-.01
        self.assertEqual(self.call(d[0], "pvp-state")["state"], "queued")
        self.now += .02
        self.assertEqual(self.call(b[0], "pvp-state")["state"], "matched")
        self.assertNotEqual(self.call(b[0], "current")["map"], self.call(b[0], "result", mission=ref["mission"])["map"])
        self.assertEqual(self.call(c[0], "pvp-state")["state"], "queued")

    def test_private_party_and_mode_isolation(self):
        team = self.party(3)
        a, b, c = team
        guest = self.register()
        ref = self.party_ref(a)
        self.assertEqual(self.call(guest, "list"), {"lobbies": []})
        self.call(guest, "pvp-state", 404)
        self.call(guest, "join", 403, lobby=ref["lobby"])
        self.call(a, "start", 409, lobby=ref["lobby"])
        self.call(b, "ready", 409, lobby=ref["lobby"], ready=True)
        self.call(c, "pvp-mode", 403, mode=1, **ref)
        self.call(guest, "pvp-state", 400, user=a["id"])
        self.call(a, "pvp-ready", 400, ready=1, **ref)
        self.call(a, "pvp-continue", 400, **ref, role=4)
        self.assertEqual(self.queue(team)["state"], "queued")
        self.call(a, "pvp-mode", mode=2, **ref)
        self.call(a, "pvp-continue", 409, **ref)
        self.assertEqual(self.call(b, "pvp-state")["mode"], 2)
        self.queue(team)
        self.call(b, "choose", role=4)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_queue"), 0)
        self.assertFalse(any(m["ready"] for m in self.call(a, "room")["members"]))
        self.queue(team)
        self.call(b, "pvp-ready", **self.party_ref(b), ready=False)
        self.assertEqual(self.call(a, "pvp-state")["state"], "party")
        self.call(a, "leave")
        self.assertTrue(self.call(b, "pvp-state")["host"])
        self.call(b, "invite", name=guest["name"])
        self.now += INVITE_TTL
        self.call(guest, "join", 403, lobby=ref["lobby"])
        self.call(b, "invite", name=guest["name"])
        self.call(guest, "join", lobby=ref["lobby"])
        self.call(b, "kick", name=guest["name"])
        self.call(guest, "join", 403, lobby=ref["lobby"])
        self.call(guest, "create")
        self.call(guest, "pvp-create", 409, size=1)

    def test_validation_auth_and_receipt(self):
        x = self.register()
        for size in (0, 2, 4, 6, True, 1.0, "3", None):
            self.call(x, "pvp-create", 400, size=size)
        for mode in (False, 5, -1, "1"):
            self.call(x, "pvp-create", 400, size=1, mode=mode)
        self.call("", "pvp-create", 401, size=1)
        self.call(self.key, "pvp-create", 401, size=1)
        self.call(x, "pvp-create", 400, size=1, map=8)
        self.call(x, "pvp-create", 400, size=1, role=7)
        a, b = self.party(1), self.party(1)
        self.queue(a)
        self.queue(b)
        m = self.call(a[0], "current")
        base = {k: m[k] for k in ("mission", "lobby")}
        ref = {**base, "claim": secrets.token_hex(16)}
        self.call(x, "ticket", 403, mission=m["mission"])
        self.call(x, "result", 403, mission=m["mission"])
        self.call(a[0], "pvp-finish", 403, winner=0, **ref)
        self.call(a[0], "handoff", 403, **ref)
        self.call(self.key, "handoff", 400, **base)
        self.call(self.key, "pvp-finish", 409, winner=0, **ref)
        first = self.call(self.key, "handoff", **ref)
        self.assertEqual(first, self.call(self.key, "handoff", **ref))
        self.call(self.key, "handoff", 409, **base, claim=secrets.token_hex(16))
        self.call(self.key, "finish", 409, won=True, eligible=[], **ref)
        for winner in (-1, 3, True, "2", None):
            self.call(self.key, "pvp-finish", 400, winner=winner, **ref)
        self.call(self.key, "pvp-finish", 403, winner=1, **base, claim=secrets.token_hex(16))
        for action in ("choose", "leave"):
            self.call(a[0], action, 409)
        self.assertFalse(self.call(self.key, "pvp-finish", winner=1, **ref)["duplicate"])
        self.assertTrue(self.call(self.key, "pvp-finish", winner=1, **ref)["duplicate"])
        self.call(self.key, "pvp-finish", 409, winner=2, **ref)
        self.call(self.key, "finish", 409, won=True, eligible=[], **ref)
        self.assertTrue(self.call(self.key, "handoff", **ref)["finished"])
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 2)

    def test_disconnect_spectator_and_forfeit_do_not_hijack_next_team(self):
        blue, red = self.party(3), self.party(3)
        self.queue(blue)
        self.queue(red)
        ref, _ = self.handoff(blue[0])
        former, quit_early, stayed = blue
        self.call(self.key, "release", **ref, id=former["id"])
        self.call(self.key, "forfeit", **ref, id=quit_early["id"])
        self.call(quit_early, "pvp-create", 403, size=1)
        self.call(quit_early, "create", 403)
        self.call(former, "pvp-create", size=1)
        solo_ref = self.party_ref(former)
        self.call(former, "pvp-continue", **solo_ref)
        self.queue(self.party(1))
        second = self.call(former, "current")
        self.call(self.key, "release", **ref, id=former["id"])
        self.call(self.key, "forfeit", 403, **ref, id=former["id"])
        self.call(self.key, "forfeit", **ref, id=quit_early["id"])
        self.call(stayed, "logout")
        stayed.update(self.call("", "login", key=stayed["key"], version=VERSION))
        self.assertEqual(self.call(stayed, "current")["mission"], ref["mission"])
        self.assertEqual(self.call(self.key, "pvp-finish", **ref, winner=1)["rewards"], 5)
        self.assertEqual(self.call(former, "current"), second)
        self.assertTrue(self.call(former, "result", mission=ref["mission"])["reward"])
        self.assertFalse(self.call(quit_early, "result", mission=ref["mission"])["reward"])
        self.assertTrue(self.call(stayed, "pvp-state")["host"])
        self.now += PENALTY_TTL
        self.call(quit_early, "pvp-create", size=1)

    def test_restart_retains_queue_match_tickets_and_result(self):
        a, b = self.party(5), self.party(5)
        waiting = self.queue(a)
        self.assertEqual(waiting["state"], "queued")
        self.db.close()
        with self.assertRaises(ValueError):
            Directory(self.path, clock=lambda: self.now, server_key=secrets.token_hex(32))
        self.open()
        self.assertEqual(self.call(a[-1], "pvp-state"), waiting)
        paired = self.queue(b)
        self.db.close()
        self.open()
        self.assertEqual(self.call(b[-1], "pvp-state"), paired)
        ref, teams = self.handoff(a[0])
        self.db.close()
        self.open()
        self.assertEqual(self.call(self.key, "handoff", **ref), teams)
        self.assertEqual(self.call(self.key, "pvp-finish", **ref, winner=2)["rewards"], 10)
        self.db.close()
        image = self.path.read_bytes()
        for value in (self.key, ref["claim"], teams["members"][0]["ticket"], a[0]["token"], a[-1]["key"]):
            self.assertNotIn(value.encode(), image)
        self.open()
        self.assertTrue(self.call(self.key, "pvp-finish", **ref, winner=2)["duplicate"])
        self.assertEqual(self.call(a[3], "result", mission=ref["mission"])["winner"], 2)
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 10)
        self.assertEqual(self.db.one("PRAGMA integrity_check"), "ok")
        with self.assertRaises(ValueError):
            migrate(self.db.db, 3)
        self.assertEqual(self.db.one("PRAGMA user_version"), 4)
        self.assertEqual(self.db.sql("PRAGMA foreign_key_check").fetchall(), [])

    def test_lost_handoff_server_timeout_and_session_expiry(self):
        a, b = self.party(1), self.party(1)
        self.queue(a)
        former = self.queue(b)["match"]["mission"]
        self.now += HANDOFF_TTL
        self.call(b[0], "current", 404)
        self.assertIsNone(self.call(a[0], "pvp-state")["last_map"])
        self.queue(a)
        matched = self.queue(b)["match"]
        self.assertNotEqual(former, matched["mission"])
        ref, _ = self.handoff(a[0])
        self.now += SESSION_TTL
        self.call(a[0], "current", 401)
        a[0].update(self.call("", "login", key=a[0]["key"], version=VERSION))
        self.assertEqual(self.call(a[0], "current"), matched | {"team": 0})
        self.now += MISSION_TTL
        self.call(self.key, "pvp-finish", 404, **ref, winner=2)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_parties"), 0)
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 0)
        self.queue(self.party(5))
        self.now += SESSION_TTL
        self.call("", "health")
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_queue"), 0)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_parties"), 0)

    def test_account_erasure_and_name_reuse(self):
        a, b = self.party(3), self.party(3)
        self.queue(a)
        self.queue(b)
        self.call(a[2], "delete", key=a[2]["key"])
        self.assertEqual(self.call(b[0], "pvp-state")["state"], "party")
        self.call(b[0], "current", 404)
        newcomer = self.register()
        self.call(a[0], "invite", name=newcomer["name"])
        self.call(newcomer, "join", lobby=self.party_ref(a[0])["lobby"])
        self.queue(a[:2]+[newcomer])
        self.queue(b)
        ref, _ = self.handoff(a[0])
        self.call(b[2], "delete", key=b[2]["key"])
        replacement = self.call("", "register", name=b[2]["name"], version=VERSION)
        self.call(replacement, "current", 404)
        self.assertEqual(self.call(self.key, "pvp-finish", winner=1, **ref)["rewards"], 5)
        self.call(replacement, "result", 403, mission=ref["mission"])
        self.call(b[1], "delete", key=b[1]["key"])
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_sides"), 4)
        self.assertEqual(self.db.sql("PRAGMA foreign_key_check").fetchall(), [])

    def test_atomic_match_and_reward_rollbacks(self):
        a, b = self.party(3), self.party(3)
        self.queue(a)
        self.db.sql("""CREATE TEMP TRIGGER fail_assignment AFTER INSERT ON roster WHEN NEW.seq=3
                    BEGIN SELECT RAISE(ABORT,'write failure'); END""")
        with self.assertRaises(sqlite3.IntegrityError):
            self.queue(b)
        self.assertEqual(self.db.one("SELECT count(*) FROM roster"), 0)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_runs"), 0)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_queue"), 1)
        self.db.sql("DROP TRIGGER fail_assignment")
        self.queue(b)
        ref, snapshot = self.handoff(a[0])
        self.db.sql("""CREATE TEMP TRIGGER fail_receipt AFTER INSERT ON results
                    BEGIN SELECT RAISE(ABORT,'write failure'); END""")
        with self.assertRaises(sqlite3.IntegrityError):
            self.call(self.key, "pvp-finish", winner=0, **ref)
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 0)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_outcomes"), 0)
        self.assertEqual(self.call(self.key, "handoff", **ref), snapshot)
        self.db.sql("DROP TRIGGER fail_receipt")
        self.assertEqual(self.call(self.key, "pvp-finish", winner=0, **ref)["rewards"], 6)
        self.assertEqual(self.db.one("SELECT count(*) FROM results"), 6)

    def test_v4_extension_preserves_existing_pve_state(self):
        pve = self.register()
        room = self.call(pve, "create", map=21)
        self.db.close()
        with contextlib.closing(sqlite3.connect(self.path)) as db:
            for table in ("pvp_queue", "pvp_parties", "pvp_runs", "pvp_sides", "pvp_outcomes"):
                db.execute("DROP TABLE " + table)
            db.commit()
        self.open()
        self.assertEqual(self.call(pve, "room")["lobby"], room["lobby"])
        self.assertEqual(self.call(pve, "list")["lobbies"][0]["map"], 21)
        self.assertEqual(self.call("", "health")["schema"], 4)
        self.assertEqual(self.queue(self.party(1))["state"], "queued")
        self.assertEqual(self.queue(self.party(1))["state"], "matched")
        self.assertEqual(len(self.call(pve, "list")["lobbies"]), 1)

    def test_concurrent_ready_and_finish(self):
        groups = [self.party(1) for _ in range(10)]
        refs = [self.party_ref(group[0]) for group in groups]
        gate = threading.Barrier(len(groups))

        def ready(index):
            gate.wait(timeout=10)
            return self.call(groups[index][0], "pvp-continue", **refs[index])

        with ThreadPoolExecutor(10) as pool:
            states = list(pool.map(ready, range(len(groups))))
        self.assertEqual(sum(r["state"] == "matched" for r in states), 5)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_runs"), 5)
        self.assertEqual(self.db.one("SELECT count(DISTINCT user) FROM roster"), 10)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_queue"), 0)
        ref, _ = self.handoff(groups[0][0])

        def settle(_):
            gate.wait(timeout=10)
            return self.call(self.key, "pvp-finish", winner=1, **ref)["duplicate"]

        with ThreadPoolExecutor(10) as pool:
            replies = list(pool.map(settle, range(10)))
        self.assertEqual(replies.count(False), 1)
        self.assertEqual(self.db.one("SELECT count(*) FROM pvp_sides"), 2)


class QueueHTTP(LocalHTTP):
    server_key = secrets.token_hex(32)

    def test_loopback_continuation(self):
        a, b, c = [self.identity(i) for i in range(3)]
        teams = {}
        for player in (a, b, c):
            status, state = self.post("pvp-create", {"size": 1, "mode": 4}, player)
            self.assertEqual(status, 200)
            teams[player] = {k: state[k] for k in ("lobby", "epoch")}
        self.assertEqual(self.post("pvp-continue", teams[a], b)[0], 403)
        self.assertEqual(self.post("pvp-continue", teams[a], a)[1]["state"], "queued")
        first = self.post("pvp-continue", teams[b], b)[1]["match"]
        ref = {k: first[k] for k in ("lobby", "mission")}
        ref["claim"] = secrets.token_hex(16)
        self.assertEqual(self.post("handoff", ref, self.server_key)[0], 200)
        result = {**ref, "winner": 2}
        self.assertEqual(self.post("pvp-finish", result, a)[0], 403)
        self.assertEqual(self.post("pvp-finish", result, self.server_key)[1]["rewards"], 2)
        self.assertEqual(self.post("pvp-continue", teams[a], a)[0], 409)
        next_state = self.post("pvp-state", {}, a)[1]
        self.assertEqual(next_state["lobby"], teams[a]["lobby"])
        self.post("pvp-continue", {k: next_state[k] for k in ("lobby", "epoch")}, a)
        second = self.post("pvp-continue", teams[c], c)[1]["match"]
        self.assertNotEqual(first["map"], second["map"])
        self.assertEqual(second["mode"], 4)
        self.assertNotEqual(first["mission"], second["mission"])
        self.assertEqual(self.post("pvp-state", {}, b)[1]["state"], "party")
