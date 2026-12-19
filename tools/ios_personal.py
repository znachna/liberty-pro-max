"""Select one wired iPad and a free Xcode team. Check the actual signing profile."""
import datetime
import json
import os
import plistlib
import re
import subprocess
import sys
from pathlib import Path


def select_team(prefs, requested):
    teams = prefs.get("IDEProvisioningTeamByIdentifier", {})
    ids = {row["teamID"] for group in teams.values() for row in group
           if row.get("isFreeProvisioningTeam") and re.fullmatch("[A-Z0-9]{10}", row.get("teamID", ""))}
    if requested:
        ids.intersection_update([requested])
    if len(ids) != 1:
        raise ValueError("Sign into one Personal Team in Xcode or specify its Team ID after --free")
    return ids.pop()


def select_device(devices, requested):
    ids = set()
    for device in devices:
        h = device.get("hardwareProperties", {})
        c = device.get("connectionProperties", {})
        d = device.get("deviceProperties", {})
        if (h.get("productType", "").startswith("iPad") and h.get("udid")
                and c.get("tunnelState") == "connected" and c.get("pairingState") == "paired"
                and c.get("transportType") == "wired" and d.get("developerModeStatus") == "enabled"):
            ids.add(h["udid"])
    if requested:
        ids.intersection_update([requested])
    if len(ids) != 1:
        raise ValueError("Connect one unlocked iPad by cable with Developer Mode on, or set LPM_IPAD_UDID")
    return ids.pop()


def verify(profile, team, bundle, device):
    ent = profile["Entitlements"]
    if ent.get("application-identifier") != team + "." + bundle or device not in profile["ProvisionedDevices"]:
        raise ValueError("Profile does not cover this app and iPad")
    if not ent.get("com.apple.developer.kernel.increased-memory-limit"):
        raise ValueError("Profile lacks Increased Memory Limit")
    expiry = profile["ExpirationDate"].replace(tzinfo=datetime.timezone.utc)
    if expiry <= datetime.datetime.now(datetime.timezone.utc):
        raise ValueError("Expired provisioning profile")
    return expiry.isoformat()


def inventory(device, bundle):
    output = subprocess.check_output([
        "xcrun", "devicectl", "device", "info", "files", "--device", device,
        "--domain-type", "appDataContainer", "--domain-identifier", bundle,
        "--subdirectory", "Documents", "--recurse", "--timeout", "120", "--json-output", "-"],
        stderr=subprocess.DEVNULL)
    result = json.loads(output[output.index(b"{"):])["result"]
    return {item["relativePath"]: item["metadata"]["size"] for item in result["files"]
            if not item["resources"]["isDirectory"]}


def payload(root, relative):
    from ios_push_game import unreadable
    path = root / relative
    if path.is_file():
        yield relative, path.stat().st_size
    else:
        for folder, _, files in os.walk(path, onerror=unreadable, followlinks=True):
            for name in files:
                file = Path(folder) / name
                yield str(file.relative_to(root)), file.stat().st_size


def compare(remote, game, mods, resume=None):
    # An uninstall removes the app container, but leaves the Mac's state
    # file behind. Only resume complete chunks that actually exist on iPad.
    from ios_push_game import ENTRIES, plan
    good, missing = [], []
    for entry in ENTRIES:
        if not (game / entry).exists():
            continue
        for item, _ in plan(game, entry):
            bad = [path for path, size in payload(game, item) if remote.get("game/" + path) != size]
            if bad:
                missing.extend(bad)
            else:
                good.append(item)
    if resume is not None:
        resume.write_text("".join(name + "\n" for name in good))
        print(f"Complete game chunks already on iPad: {len(good)}")
        return
    if not (game / "GTAIV.exe").is_file():
        raise ValueError("Missing GTAIV.exe on Mac")
    mod_files = list(payload(mods, ".")) if mods.is_dir() else []
    missing.extend(path for path, size in mod_files if remote.get("gtaiv/drive_c/mods/" + path) != size)
    if missing:
        raise ValueError(f"Missing or wrong size on iPad: {len(missing)} files, including {missing[:4]}")
    print(f"Verified file names and sizes: {len(good)} game chunks, {len(mod_files)} mod files")


def main():
    run = subprocess.check_output
    command, *args = sys.argv[1:]
    if command == "team":
        prefs = plistlib.loads(run(["defaults", "export", "com.apple.dt.Xcode", "-"]))
        print(select_team(prefs, args[0] if args else None))
    elif command == "device":
        output = run(["xcrun", "devicectl", "list", "devices", "--timeout", "15", "--json-output", "-"],
                     stderr=subprocess.DEVNULL)
        devices = json.loads(output[output.index(b"{"):])["result"]["devices"]
        print(select_device(devices, os.environ.get("LPM_IPAD_UDID")))
    elif command == "check":
        profile = plistlib.loads(run(["security", "cms", "-D", "-i", args[0]]))
        print("Personal Team profile valid until", verify(profile, *args[1:]))
    elif command in ("resume", "verify"):
        device, bundle, game, mods, *state = args
        compare(inventory(device, bundle), Path(game), Path(mods),
                Path(state[0]) if command == "resume" else None)
    else:
        raise ValueError("Expected team, device or check")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
