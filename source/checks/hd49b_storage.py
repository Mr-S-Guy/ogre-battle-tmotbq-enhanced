"""Linux temporary storage checks. Usage: python3 hd49b_storage.py GAME_EXE INSTALLER_EXE ROM
Supply a local US SNES game file. The only test files are under a new temporary directory.
"""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

game, installer, source = (Path(p).absolute() for p in sys.argv[1:4])
env = {k: v for k, v in os.environ.items() if not k.startswith("OGRE_INSTALL_")}
env.update(SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_RENDER_DRIVER="software")


def run(*cmd, ok=False):
    r = subprocess.run(cmd, cwd=root, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
    assert r.returncode == (0 if ok else 1), (r.returncode, r.stdout[-300:])
    return r.stdout


def snapshot():
    # Record symlinks as links. Do not traverse them to inventory files.
    return {p.relative_to(root): ("link", os.readlink(p)) if p.is_symlink() else
            ("dir",) if p.is_dir() else ("file", p.read_bytes()) for p in root.rglob("*")}


with tempfile.TemporaryDirectory(prefix="hd49-storage-") as tmp:
    root = Path(tmp)
    other = root / "Unrelated folder"
    other.mkdir()
    (other / "keep.txt").write_text("Unchanged")
    for i, leaf in enumerate((".", "data", "user", "mods", "data/base")):
        destination = root / f"Setup {i}"
        link = destination / leaf
        link.parent.mkdir(exist_ok=True, parents=True)
        for target in (other, root / "Missing folder"):
            link.symlink_to(target, target_is_directory=True)
            before = snapshot()
            for suffix in ("", "/", "/."):
                out = run(installer, "--no-gui", source, "--dest", str(destination) + suffix)
                assert b"regular folders" in out, out[-300:]
                assert before == snapshot()
            link.unlink()
    print("PASS 30 linked or dangling setup folders. No new locks, directories or changes outside setup.")

    install = root / "New folder" / "HD49b Ü"
    run(installer, "--no-gui", source, "--dest", install, ok=True)
    args = (game, "--data", install, "--verify-install")
    assert b"verified" in run(*args, ok=True)
    profile = install / "user"
    backup = install / "original"
    profile.rename(backup)
    for target in (other, root / "Missing folder"):
        profile.symlink_to(target, target_is_directory=True)
        before = snapshot()
        for suffix in (None, "", "/", "/."):
            options = () if suffix is None else ("--user", str(profile) + suffix)
            assert b"must be a regular folder" in run(*args, *options)
            assert snapshot() == before
        profile.unlink()
    print("PASS 8 linked or dangling default and custom profile paths. No profile writes.")
    backup.rename(profile)
    (profile / "keep.txt").write_text("Existing")
    assert b"verified" in run(*args, ok=True)
    assert (profile / "keep.txt").read_text() == "Existing"
    custom = root / "My saves" / "First"
    for suffix in ("", "/", "/."):
        assert b"verified" in run(*args, "--user", str(custom) + suffix, ok=True)
    assert (custom / ".hd49.lock").is_file()
    assert not list(root.rglob(".check-*"))
    print("PASS new and existing ordinary folders, nested Unicode paths, custom profiles and restarts.")
