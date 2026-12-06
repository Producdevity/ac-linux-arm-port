#!/usr/bin/env python3
"""Export the pinned Nookery tree and apply the port's patch series.

The submodule third_party/nookery (with its extern/aurora and extern/borealis
submodules) stays untouched. Its tracked files are copied to the output, then
patches/aurora/series is applied inside extern/aurora and patches/nookery/series
at the root. Series entries named starlet/<file> come from the pinned Starlet
submodule's integrations/aurora directory; the others are this port's own."""
import argparse
import filecmp
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MARKER = ".ac-port.json"


def git(cwd, *args):
    return subprocess.run(["git", "-C", str(cwd), *args], check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE)


def tree_digest(root):
    digest = hashlib.sha256()
    for path in sorted(root.rglob("*")):
        relative = path.relative_to(root).as_posix()
        if relative == MARKER or (path.is_dir() and not path.is_symlink()):
            continue
        digest.update(relative.encode() + b"\0")
        if path.is_symlink():
            digest.update(b"link\0" + os.readlink(path).encode())
        else:
            digest.update(str(path.stat().st_mode & 0o777).encode() + b"\0")
            digest.update(path.read_bytes())
        digest.update(b"\0")
    return digest.hexdigest()


def read_series(series_path, starlet):
    patches = []
    names = series_path.read_text().splitlines() if series_path.exists() else []
    for name in names:
        name = name.strip()
        if not name or name.startswith("#"):
            continue
        if name.startswith("starlet/"):
            base = (starlet / "integrations/aurora").resolve()
            patch = (base / name[len("starlet/"):]).resolve()
        else:
            base = series_path.parent.resolve()
            patch = (base / name).resolve()
        if patch.parent != base or patch.suffix != ".patch" or not patch.is_file():
            raise ValueError(f"Invalid patch entry in {series_path.name}: {name}")
        if patch in patches:
            raise ValueError(f"Duplicate patch entry: {name}")
        patches.append(patch)
    return patches


def check_pins(source, lock):
    for directory, key in ((source, "revision"), (source / "extern/aurora", "aurora"),
                           (source / "extern/borealis", "borealis")):
        actual = git(directory, "rev-parse", "HEAD").stdout.decode().strip()
        if actual != lock[key]:
            raise ValueError(f"{directory.relative_to(ROOT)} is at {actual}, the lock pins {lock[key]}; "
                             "run git submodule update --init --recursive")
    if git(source, "status", "--porcelain", "--untracked-files=normal", "--ignore-submodules=none").stdout:
        raise ValueError("third_party/nookery must be pristine")


def export(source, stage):
    listing = git(source, "ls-files", "-z", "--recurse-submodules").stdout.decode()
    for relative in filter(None, listing.split("\0")):
        src = source / relative
        dst = stage / relative
        if src.is_dir() and not src.is_symlink():
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        if src.is_symlink():
            os.symlink(os.readlink(src), dst)
        else:
            shutil.copy2(src, dst)


def apply(stage, patches, directory=None):
    for patch in patches:
        args = ["git", "-C", str(stage), "apply", "--whitespace=nowarn"]
        if directory:
            args.append(f"--directory={directory}")
        result = subprocess.run(args + [str(patch)], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if result.returncode != 0:
            raise RuntimeError(f"{patch.name} does not apply:\n{result.stderr.decode(errors='replace')}")


def prepare(source, starlet, output, lock_path):
    if output.is_symlink():
        raise ValueError("Generated output must not be a symlink")
    source, output = source.resolve(), output.resolve()
    if output == source or source in output.parents or output in source.parents:
        raise ValueError("Generated output must be separate from upstream")
    lock = json.loads(lock_path.read_text())
    check_pins(source, lock)
    aurora_patches = read_series(ROOT / "patches/aurora/series", starlet)
    nookery_patches = read_series(ROOT / "patches/nookery/series", starlet)
    identity = {
        "lock": lock,
        "aurora": [{"name": p.name, "sha256": hashlib.sha256(p.read_bytes()).hexdigest()}
                   for p in aurora_patches],
        "nookery": [{"name": p.name, "sha256": hashlib.sha256(p.read_bytes()).hexdigest()}
                    for p in nookery_patches],
        "preparer": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    }
    marker = output / MARKER
    if output.exists():
        if not marker.is_file():
            raise ValueError(f"Refusing to replace unmanaged output: {output}")
        previous = json.loads(marker.read_text())
        if not isinstance(previous, dict) or "inputs" not in previous or "tree_sha256" not in previous:
            raise ValueError(f"Refusing to replace unrecognized output: {output}")
        if tree_digest(output) != previous["tree_sha256"]:
            raise ValueError("Generated source was modified; preserve and inspect that build tree")
        if previous["inputs"] == identity:
            print(f"Nookery {lock['revision'][:10]}: source already prepared")
            return
    output.parent.mkdir(parents=True, exist_ok=True)
    stage = Path(tempfile.mkdtemp(prefix=f".{output.name}-", dir=output.parent))
    try:
        export(source, stage)
        # git apply needs a repository of its own: the output may sit inside this one.
        git(stage, "init", "--quiet")
        apply(stage, aurora_patches, "extern/aurora")
        apply(stage, nookery_patches)
        shutil.rmtree(stage / ".git")
        if output.exists():
            # Unchanged files keep their timestamps, so a new patch rebuilds only what it touches.
            # Changed files get the current time: the export keeps upstream's older timestamps,
            # which would hide a removed patch from the build.
            for path in stage.rglob("*"):
                previous = output / path.relative_to(stage)
                if path.is_symlink() or previous.is_symlink() or not path.is_file():
                    continue
                if (previous.is_file() and path.stat().st_mode == previous.stat().st_mode and
                        filecmp.cmp(path, previous, shallow=False)):
                    os.utime(path, ns=(path.stat().st_atime_ns, previous.stat().st_mtime_ns))
                else:
                    os.utime(path)
        (stage / MARKER).write_text(json.dumps(
            {"inputs": identity, "tree_sha256": tree_digest(stage)}, indent=2) + "\n")
        backup = output.with_name(output.name + ".previous")
        if backup.exists():
            raise ValueError(f"Previous output requires inspection: {backup}")
        if output.exists():
            output.rename(backup)
        try:
            stage.rename(output)
        except BaseException:
            if backup.exists():
                backup.rename(output)
            raise
        if backup.exists():
            shutil.rmtree(backup)
        print(f"Nookery {lock['revision'][:10]}: prepared with {len(aurora_patches)} Aurora and "
              f"{len(nookery_patches)} Nookery patches")
    finally:
        if stage.exists():
            shutil.rmtree(stage)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT / "third_party/nookery")
    parser.add_argument("--starlet", type=Path, default=ROOT / "third_party/starlet")
    parser.add_argument("--lock", type=Path, default=ROOT / "third_party/nookery.lock.json")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        prepare(args.source, args.starlet.resolve(), args.output, args.lock)
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        detail = getattr(error, "stderr", b"")
        print(f"Nookery preparation failed: {error}", file=sys.stderr)
        if detail:
            print(detail.decode(errors="replace"), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
