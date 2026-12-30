"""UE editor integration. Two real, shortened loopback arena games, A+B then A+C."""
import argparse
import contextlib
import http.client
import json
import os
from pathlib import Path
import re
import secrets
import socket
import subprocess
import sys
import threading
import time

import directory
from server import ADDRESS, Lab

ROOT = Path(__file__).resolve().parents[2]
PROJECT = ROOT / "Frontier.uproject"
FLAGS = (
    "-game -FrontierNetProbe -FrontierQueueTest -FrontierDirectoryArena -nullrhi -seconds=160 "
    "-unattended -nosplash -NoSound -NoVSync -NoP4 -NoLoadingScreen -NoCrashDialog -NoCrashReportClient "
    "-NoOnlineSubsystem -NoEOS -NoAnalytics -NoEpicPortal -NoSendAnalytics -NoScreenMessages -NoLogTimes "
    "-forcelogflush -Multiprocess -NoAutoSDK -NoTurnkey -NoUBA -NoXGE -NoDependsGathering -NoMessaging "
    "-NoZen -NoSharedDDC -NoRemoteShaderCompile -FrontierMobileQA -corelimit=2 "
    "-DDC=(EnginePak=InstalledEnginePak,Local) "
    "-DisablePlugins=RuntimeTelemetry,StudioTelemetry,EditorTelemetry,HttpInsights,OnlineSubsystemEOS,"
    "EOSShared,EOSVoiceChat,ModelContextProtocol,AIAssistant,LauncherChunkInstaller,Sentry "
    "-ini:Engine:[HTTP]:bEnableHttp=False,[HTTP]:bUseNullHttp=True,[Zen]:AutoLaunch=False,"
    "[CrashReportClient]:bSendLogFile=False,[CrashReportClient]:bAgreeToCrashUpload=False,"
    "[CrashReportClient]:bSendUnattendedBugReports=False,[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False,"
    "[/Script/Engine.Engine]:MediumFontName=/Engine/EngineFonts/Roboto.Roboto,"
    '[/Script/Engine.Engine]:SmallFontName=/Engine/EngineFonts/Roboto.Roboto -ExecCmds="t.MaxFPS 40"'
)
BAD = re.compile(r"FRONTIER_\w+ FAIL(?:ED)?\b|Fatal error|Ensure condition failed|Assertion failed|Log\w+: Error:", re.I)
PASS = re.compile(r"FRONTIER_QUEUE PASS seat=(\d+) id=(\d+) role=(\d+) team=(\d) receipt=1\b")


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def post(port, route, actor=None, **data):
    headers = {"Content-Type": "application/json"}
    if actor:
        headers["Authorization"] = "Bearer " + actor["token"]
    with contextlib.closing(http.client.HTTPConnection(ADDRESS, port, timeout=6)) as client:
        client.request("POST", "/v1/" + route, json.dumps(data).encode(), headers)
        reply = client.getresponse()
        require(reply.status == 200, f"C13 {route} HTTP {reply.status}")
        return json.loads(reply.read())


def create(port, label, size, mode):
    team = []
    for index in range(size):
        name = f"Pilot{label}{index+1}QA"
        player = post(port, "register", name=name, version=directory.VERSION)
        player.pop("key")
        player.update(role=player["id"] % 6, name=name)
        if not team:
            lobby = post(port, "pvp-create", player, role=player["role"], size=size, mode=mode)["lobby"]
        else:
            post(port, "invite", team[0], name=name)
            post(port, "join", player, lobby=lobby, role=player["role"])
        player["lobby"] = lobby
        team.append(player)
    return team


def queue(port, team):
    leader = team[0]
    state = post(port, "pvp-state", leader)
    require(state["lobby"] == leader["lobby"] and state["state"] == "party" and
            [(m["name"], m["role"]) for m in state["members"]] == [(p["name"], p["role"]) for p in team],
            "Party membership changed")
    for player in team:
        result = post(port, "pvp-continue", player, lobby=state["lobby"], epoch=state["epoch"])
    return result


def launch(exe, folder, mailbox, game_port, number, assignment, total, pilot, env_extra):
    side = "Join" if pilot else "Server"
    ident = pilot["id"] if pilot else 0
    role = pilot["role"] if pilot else 0
    arena = 0 if pilot else assignment["map"]
    profile = folder / f"C9Pilot{ident}"
    profile.mkdir(exist_ok=True)
    require(profile.resolve().parent == folder, "Profile outside test root")
    log = folder / f"round{number}-p{ident}.log"
    url = (f"/Game/Maps/RedArsenal?Mission=2?Party={total}?Duel={int(total==2)}?Port={game_port}"
           f"?Pilot={role}?Arena={arena}?Rules={assignment['mode']}?Link={side}")
    grouped = "-FrontierArenaSeats" if total == 10 and pilot else ""
    # Windows UE parsing expects -Key="path with spaces", not "-Key=path with spaces".
    command = (f'"{exe}" "{PROJECT}" {url} {FLAGS} {grouped} -UserDir="{profile}" '
               f'-abslog="{log}" -FrontierMailbox="{mailbox}"')
    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("FRONTIER_C13_")}
    env.update({"FRONTIER_C13_" + key: str(value) for key, value in env_extra.items()})
    child = subprocess.Popen(command, executable=str(exe), cwd=exe.parent, env=env,
                             stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                             creationflags=subprocess.CREATE_NO_WINDOW)
    return child, log, ident


def read_log(log):
    try:
        return log.read_text(encoding="utf-8-sig", errors="replace")
    except (FileNotFoundError, PermissionError):
        return ""


def play(exe, folder, mailbox, port, key, game_port, number, a, opponent, previous):
    require(queue(port, a)["state"] == "queued", "A did not start searching")
    matched = queue(port, opponent)
    require(matched["state"] == "matched", "Missing opponent")
    match = matched["match"]
    require(match["lobby"] == a[0]["lobby"] and 1 <= match["map"] <= 30 and 1 <= match["mode"] <= 4
            and match["size"] == len(a) and match["map"] != previous, "Incorrect assignment")
    players = [player for pair in zip(a, opponent) for player in pair]
    total = len(players)
    tickets = []
    for seat, player in enumerate(players):
        current = post(port, "current", player)
        require(current == {**match, "team": seat % 2}, "Different mission or team")
        proof = post(port, "ticket", player, mission=match["mission"])
        require(proof["id"] == player["id"] and proof["role"] == player["role"] and
                re.fullmatch("[a-f0-9]{32}", proof["ticket"]) and proof["ticket"] not in tickets,
                "Invalid personal ticket")
        tickets.append(proof["ticket"])
    before = set(mailbox.rglob("*.outcome"))
    server_env = dict(SERVER_KEY=key, CLAIM=secrets.token_hex(16), LOBBY=match["lobby"],
                      PORT=port, MISSION=match["mission"])
    common = (exe, folder, mailbox, game_port, number, match, total)
    jobs = []
    try:
        jobs.append(launch(*common, None, server_env))
        server, server_log, _ = jobs[0]
        deadline = time.monotonic() + 100
        while "FRONTIER_LINK READY" not in read_log(server_log):
            require(server.poll() is None and time.monotonic() < deadline, f"Server not ready: {server_log}")
            time.sleep(.2)
        # On 24 GB hosts, keep ten isolated UDP sessions in two headless UE
        # processes. No token, profile or command crosses to the opposing side.
        seats = [[i] for i in range(total)] if total < 10 else [list(range(s, total, 2)) for s in (0, 1)]
        for group in seats:
            credentials = {"TICKET": tickets[group[0]]}
            for offset, seat in enumerate(group[1:], 1):
                credentials[f"TICKET_{offset}"] = tickets[seat]
                credentials[f"ROLE_{offset}"] = players[seat]["role"]
            jobs.append(launch(*common, players[group[0]], credentials))
        deadline = time.monotonic() + 220
        while True:
            pending = False
            for child, log, _ in jobs:
                code = child.poll()
                require(code in (None, 0), f"UE exit code {code}: {log}")
                if code is None:
                    pending = True
                    require(time.monotonic() < deadline, f"UE timeout: {log}")
            if not pending:
                break
            time.sleep(.25)
    finally:
        for child, _, _ in jobs:
            if child.poll() is None:
                child.kill()
            child.wait(timeout=15)
    for position, (_, log, ident) in enumerate(jobs):
        text = read_log(log)
        require(not BAD.search(text), f"UE reported errors: {log}")
        require(not any(value in text for value in [key, server_env["CLAIM"], *tickets]), f"Credential in log: {log}")
        if not ident:
            require(re.search(rf"FRONTIER_QUEUE PASS server={total}\b", text), f"Missing server pass: {log}")
            continue
        expected = [(s, match["map"], players[s]["role"], s % 2) for s in seats[position-1]]
        actual = [tuple(map(int, row)) for row in PASS.findall(text)]
        require(sorted(actual) == expected, f"Incorrect seat/receipt: {log}")
    winners = set()
    for seat, player in enumerate(players):
        result = post(port, "result", player, mission=match["mission"])
        require(result["mission"] == match["mission"] and result["map"] == match["map"] and
                result["mode"] == match["mode"] and result["team"] == seat % 2 and
                result["size"] == len(a) and result["reward"] and result["won"] == (result["winner"] == seat % 2),
                "Incorrect participation result")
        winners.add(result["winner"])
    require(len(winners) == 1, "Conflicting results")
    files = set(mailbox.rglob("*.outcome"))
    fresh = files - before
    require(before <= files and len(fresh) == total and len({f.parent for f in fresh}) == total,
            "Incorrect number of new owner receipts")
    owners = {f.parent for f in fresh}
    print(f"ROUND={number} arena={match['map']} rules={match['mode']} receipts={len(fresh)}", flush=True)
    return match["map"], owners


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--size", type=int, choices=(1, 3, 5), default=1)
    parser.add_argument("--mode", "--rules", type=int, choices=range(5), default=0)
    parser.add_argument("--port", type=int, default=0)
    parser.add_argument("--engine", type=Path, default=Path.home() / "Epic Games" / "UE_5.9")
    args = parser.parse_args()
    require(os.name == "nt" and PROJECT.is_file(), "Requires a Windows FrontierUE workspace")
    engine = args.engine.resolve()
    exe = (engine if engine.name.lower() == "engine" else engine / "Engine") / "Binaries/Win64/UnrealEditor-Cmd.exe"
    require(exe.is_file(), "UnrealEditor-Cmd.exe unavailable")
    require(args.port == 0 or 1024 <= args.port <= 65534, "Invalid game port")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind((ADDRESS, args.port))
        game_port = probe.getsockname()[1]
    folder = ROOT / "Saved" / ("ArenaQueue_" + secrets.token_hex(6))
    folder.mkdir(parents=True, exist_ok=False)
    require(folder.resolve() == folder, "Unexpected test folder redirection")
    mailbox = folder / "FrontierDeferred"
    mailbox.mkdir()
    print(f"RUN={folder}", flush=True)
    # This process owns a disposable in-memory directory. Allow a cold editor
    # to load before handoff. No change to the standalone catalogue timeout.
    directory.HANDOFF_TTL = 120
    key = secrets.token_hex(32)
    with Lab(server_key=key) as lab:
        thread = threading.Thread(target=lab.serve_forever, args=(.05,))
        thread.start()
        try:
            port = lab.server_port
            a, b, c = [create(port, label, args.size, args.mode) for label in "ABC"]
            common = (exe, folder, mailbox, port, key, game_port)
            first, ab = play(*common, 1, a, b, None)
            second, ac = play(*common, 2, a, c, first)
            require(len(ab & ac) == args.size, "Wrong number of returning UE owners")
            require(post(port, "pvp-state", b[0])["state"] == "party", "Previous opponent lost party")
            print(f"FRONTIER_DIRECTORY_ARENA PASS size={args.size} old={first} new={second} "
                  f"retained={len(ab & ac)} payouts={args.size*4}", flush=True)
        finally:
            lab.shutdown()
            thread.join()


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        print(f"FAIL {error}", file=sys.stderr)
        sys.exit(1)
    except Exception as error:
        print(f"FAIL {type(error).__name__}", file=sys.stderr)
        sys.exit(1)
