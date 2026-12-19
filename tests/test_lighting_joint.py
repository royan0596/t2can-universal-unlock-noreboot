"""Offline driver-free contract: python -B tests/test_lighting_joint.py

Needs Node and a host C++17 compiler (VS x64 tools shell or CXX).
Optional --log20 checks the immutable five-case transcript; --capture writes
only handler text. No build products go into the source tree.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
LOG20 = "e4b3e1b3778c57d14cad84db5b3908d85b27b9b21f88649ae6e91357e4ba6c0b"
ORIGINAL = ("no_session_data", "both_fresh_idle", "at_first_expiry", "session_active", "usb_hold")


def single(source, pattern):
    found = list(re.finditer(pattern, source, re.MULTILINE))
    if len(found) != 1:
        raise ValueError(f"Expected one production definition: {pattern} ({len(found)} found)")
    return found[0].group(0)


def policy(temp):
    # Pull only pure observations/priority into the host translation unit.
    # No hand-copied deadlines and no stand-in for the priority decision.
    source = (ROOT / "vehicle_logic.h").read_text(encoding="utf8")
    fragments = ["static int stateMux;", "static uint8_t &activeVehicleTopology = topology;"]
    for name in ("gateSummoning lastAca sprSeen lastSprRaw acaValid sprValid lastAcaMillis "
                 "lastSprMillis gear118State gear186State gear118Raw gear186Raw gear118Ms "
                 "gear186Ms SUMMON_GEAR_FRESH_MS SUMMON_ACA_FRESH_MS SUMMON_SPR_FRESH_MS").split():
        fragments.append(single(source, rf"^static (?:volatile|constexpr) \w+ {name} *= *[^;\n]+;"))
    for name in ("activeSummonRoute", "summonFreshGearDecisionLocked", "r79FreshGearRawLocked",
                 "r79RemoteStartupEvidenceLocked", "summonPriorityStateLocked", "summonPriorityStateSnapshot"):
        fragments.append(single(source, rf"^static \w+ {name}\([^;\n]*\) \{{\n(?:[^\n]*\n)*?^\}}$"))
    text = ("\n".join(fragments) + "\n").encode()
    filename = "preview_policy_from_target.inc"
    if (HERE / filename).exists():
        raise RuntimeError("Local file would shadow the generated test policy")
    (temp / filename).write_bytes(text)
    print("Policy extracted from vehicle_logic.h SHA256:", hashlib.sha256(text).hexdigest())


def run(temp, *args, capture=False):
    print(">", subprocess.list2cmdline(list(map(str, args))), flush=True)
    result = subprocess.run(args, cwd=temp, stdout=subprocess.PIPE if capture else None, timeout=90)
    print("exit:", result.returncode, flush=True)
    result.check_returncode()
    return result.stdout


def compile_host(temp, source):
    cxx = os.environ.get("CXX") or ("cl.exe" if shutil.which("cl.exe") else "c++")
    exe = temp / (source.stem + (".exe" if os.name == "nt" else ""))
    if Path(cxx).name.lower() in ("cl", "cl.exe"):
        run(temp, cxx, "/nologo", "/W4", "/std:c++17", "/EHsc", "/utf-8",
            "/I" + str(temp), source, "/Fe:" + str(exe))
    else:
        run(temp, cxx, "-std=c++17", "-Wall", "-Wextra", "-I", temp, source, "-o", exe)
    return exe


def unique(pairs):
    data = dict(pairs)
    if len(data) != len(pairs):
        raise ValueError("Duplicate key in handler JSON")
    return data


def validate(text, original):
    records = {}
    for line in text.splitlines():
        case, kind, status, raw = line.split("\t")
        if (case, kind) in records or status != ("409" if case == "denied" else "200"):
            raise ValueError(line)
        if not isinstance(json.loads(raw, object_pairs_hook=unique), dict):
            raise ValueError("Expected a JSON object from handler")
        records[case, kind] = raw
    if original:
        data = original.read_bytes()
        if hashlib.sha256(data).hexdigest() != LOG20:
            raise ValueError("Unexpected original log 20 SHA256")
        before = {}
        for line in data.decode("utf-8-sig").splitlines():
            if line.startswith(tuple(k + " " for k in ORIGINAL)):
                case, kind, raw = line.split(" ", 2)
                if (case,kind) in before:
                    raise ValueError("Duplicate legacy response")
                before[case,kind] = raw
        if before != {(k,kind): records[k,kind] for k in ORIGINAL for kind in ("lights","session")}:
            raise ValueError("Handler response body changed from log 20")
        print("PASS log20 SHA256", LOG20, "and 10/10 exact JSON bodies")


def test_joint(log20=None, capture=None, browser=False, screenshots=None):
    if not __debug__:
        raise RuntimeError("Host assertions must be enabled")
    with tempfile.TemporaryDirectory(prefix="t2-joint-") as directory:
        temp = Path(directory)
        policy(temp)
        run(temp, compile_host(temp, HERE / "test_lighting_interlocks.cpp"))
        binary = compile_host(temp, HERE / "lighting_monitor_fixture.cpp")
        text = run(temp, binary, capture=True).decode("utf8").replace("\r\n", "\n")
        validate(text, log20)
        transcript = temp / "responses.tsv"
        transcript.write_bytes(text.encode("utf8"))
        print("Captured", len(text.splitlines()), "handler bodies; SHA256",
              hashlib.sha256(transcript.read_bytes()).hexdigest())
        run(temp, "node", HERE / "test_lighting_monitor_ui.js")
        run(temp, "node", HERE / "lighting_joint_ui.js", transcript)
        if browser:
            from lighting_joint_browser import check_packed
            check_packed(temp, transcript, screenshots, run)
        if capture:
            with capture.open("xb") as output:
                output.write(transcript.read_bytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--log20", type=Path)
    parser.add_argument("--capture", type=Path)
    parser.add_argument("--browser", action="store_true", help="Also test packed pages with local Playwright/Chromium")
    parser.add_argument("--screenshots", type=Path, help="Save browser evidence outside the repository")
    options = parser.parse_args()
    test_joint(**vars(options))
