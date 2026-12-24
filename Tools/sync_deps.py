#!/usr/bin/env python3
"""Assembles the dependencies listed in fudo-deps.json (the Fudo plugin from FudoEngine) into this project.

Each dependency is assembled into its "root" folder (e.g. Plugins/Fudo) as its "layout" file says.
That file is in the dependency itself (for FudoEngine, Integrations/Unreal/plugin-layout.json) and is read from the commit that is used,
so what goes where is written only in the dependency, and always matches its files.
Each of its "mappings" puts a folder or a file ("from") at a path in the root ("to"):
the mapping whose "to" is "" is the plugin itself, and the others put more folders or files into it
(e.g. the core libraries' include/ and src/ into the FudoEngine module).
The commit that is used is pinned in fudo-deps.lock.json, so a change in FudoEngine never changes this project by itself.

Usage:
    python Tools/sync_deps.py                                  Copy the commits in the lock file (the first run resolves "ref" and writes the lock)
    python Tools/sync_deps.py --update                         Move the lock to the latest commit of "ref", then copy
    python Tools/sync_deps.py --check                          Check that the copies match the lock (no network, exit 1 if not)
    python Tools/sync_deps.py --local FudoEngine=../FudoEngine Copy from a local working copy (the lock is not changed)
    python Tools/sync_deps.py --link FudoEngine=../FudoEngine  Link to a local working copy with junctions (Windows, for daily work)
    Add --yes to delete what the command replaces without asking (e.g. when run from another script).

In link mode, the root folder is a junction to the plugin folder of the working copy,
so a file opened from the Unreal project is the working copy's file, and a change can be built right away.
The folders that the other mappings put into the plugin are junctions inside the working copy,
which the working copy has to ignore (they are not committed there).
--check fails while a root is linked, because a working copy is not the locked commit.

The script only deletes what it made itself: a root with its marker, and the junctions and files that --link put in.
Anything else in their place stops it with an error.
Before deleting, it lists what it would delete and asks, unless --yes is given. If there is no answer to read (e.g. no input), it stops.

Requires Python 3.8+ and git.
"""

import argparse
import datetime
import hashlib
import json
import os
import shutil
import stat
import subprocess
import sys
from pathlib import Path

PROJECT_DIR = Path(__file__).resolve().parent.parent
CONFIG_PATH = PROJECT_DIR / "fudo-deps.json"
LOCK_PATH = PROJECT_DIR / "fudo-deps.lock.json"
CACHE_DIR = PROJECT_DIR / ".deps"

# Written into each root folder: where its contents came from, and their hash for --check
MARKER_NAME = ".fudo-sync.json"

# Folders that the editor builds into a root folder. They are not part of the dependency, so they are not hashed.
GENERATED_DIRS = {"Binaries", "Intermediate"}

# The files that --link copied into working copies, with their hashes:
# only those are replaced by a later --link, never a file that someone else put there or changed
LINKED_FILES_PATH = CACHE_DIR / "linked-files.json"

# The prefix that Windows puts in front of a junction's target
EXTENDED_PATH_PREFIX = "\\\\?\\"

# Windows: the attribute of junctions and symbolic links (stat.FILE_ATTRIBUTE_REPARSE_POINT, defined here for older Pythons)
REPARSE_POINT_ATTRIBUTE = 0x400


class SyncError(Exception):
    """A failure to report to the user, without a stack trace."""


# --- Configuration ---


def load_config():
    if not CONFIG_PATH.is_file():
        raise SyncError(f"{CONFIG_PATH.name} was not found next to the Tools folder")
    with CONFIG_PATH.open(encoding="utf-8") as file:
        config = json.load(file)
    for name, dep in config.items():
        for key in ("repo", "ref", "root", "layout"):
            if key not in dep:
                raise SyncError(f'{name}: "{key}" is missing in {CONFIG_PATH.name}')
        get_root(name, dep)
    return config


def get_root(name, dep):
    """The root folder of a dependency, which has to be inside this project (it is deleted and recreated)."""
    # normpath, not resolve: a root that is a junction must stay a path inside the project
    root = Path(os.path.normpath(PROJECT_DIR / dep["root"]))
    if PROJECT_DIR not in root.parents:
        raise SyncError(f'{name}: "root" must be a folder inside the project')
    return root


def load_mappings(name, dep, source):
    """The mappings of the layout file in a working copy (the cache at the commit that is used, or a local one)."""
    layout_path = source / dep["layout"]
    if not layout_path.is_file():
        raise SyncError(f"{name}: {layout_path} was not found. The commit may be older than the layout file, so use a newer one")
    with layout_path.open(encoding="utf-8") as file:
        mappings = json.load(file).get("mappings", [])
    root_mappings = [mapping for mapping in mappings if mapping["to"] == ""]
    if len(root_mappings) != 1:
        raise SyncError(f'{name}: exactly one mapping of {layout_path} must have "to": "" (the folder that becomes the root)')
    return mappings


def get_root_mapping(mappings):
    return next(mapping for mapping in mappings if mapping["to"] == "")


def load_lock():
    if not LOCK_PATH.is_file():
        return {}
    with LOCK_PATH.open(encoding="utf-8") as file:
        return json.load(file)


def save_lock(lock):
    with LOCK_PATH.open("w", encoding="utf-8", newline="\n") as file:
        json.dump(lock, file, indent=2, sort_keys=True)
        file.write("\n")


def parse_sources(values, config):
    """Parses NAME=PATH arguments of --local / --link."""
    sources = {}
    for value in values:
        name, separator, path = value.partition("=")
        if separator == "" or name not in config:
            raise SyncError(f'"{value}" must be NAME=PATH, with a NAME from {CONFIG_PATH.name}')
        source = (Path.cwd() / path).resolve()
        if not (source / ".git").exists():
            raise SyncError(f"{name}: {source} is not a git working copy")
        sources[name] = source
    return sources


# --- File system ---


def is_link(path):
    """True for a symbolic link or a junction (which Path.is_symlink does not report on older Pythons)."""
    try:
        status = os.lstat(path)
    except FileNotFoundError:
        return False
    if stat.S_ISLNK(status.st_mode):
        return True
    return bool(getattr(status, "st_file_attributes", 0) & REPARSE_POINT_ATTRIBUTE)


def remove_path(path):
    """Removes a file or a folder. A link is removed by itself, never together with the folder it points to.

    shutil.rmtree is not used on purpose: depending on the Python version,
    it may go through a junction and delete the files of the working copy it points to.
    """
    if not is_link(path) and not os.path.lexists(path):
        return
    if is_link(path):
        try:
            os.rmdir(path)
        except OSError:
            os.unlink(path)
        return
    if os.path.isdir(path):
        with os.scandir(path) as entries:
            for entry in entries:
                remove_path(entry.path)
        os.rmdir(path)
        return
    os.chmod(path, stat.S_IWRITE)
    os.unlink(path)


def make_junction(link, target):
    if os.name != "nt":
        raise SyncError("--link uses junctions, which are only available on Windows")
    # Created directly with the Windows API, not with cmd's mklink:
    # cmd would treat characters such as & in a path as its own syntax
    import _winapi

    try:
        _winapi.CreateJunction(str(target), str(link))
    except OSError as error:
        raise SyncError(f"could not create a junction {link} -> {target}: {error}")


def get_link_target(path):
    """The path that a junction or symbolic link points to, or None if it cannot be read."""
    try:
        target = os.readlink(path)
    except OSError:
        return None
    return target[len(EXTENDED_PATH_PREFIX) :] if target.startswith(EXTENDED_PATH_PREFIX) else target


def is_same_path(a, b):
    return os.path.normcase(os.path.abspath(a)) == os.path.normcase(os.path.abspath(b))


def hash_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def load_linked_files():
    if not LINKED_FILES_PATH.is_file():
        return {}
    with LINKED_FILES_PATH.open(encoding="utf-8") as file:
        return json.load(file)


def save_linked_files(linked_files):
    CACHE_DIR.mkdir(exist_ok=True)
    with LINKED_FILES_PATH.open("w", encoding="utf-8", newline="\n") as file:
        json.dump(linked_files, file, indent=2, sort_keys=True)
        file.write("\n")


def check_root_replaceable(name, root):
    """Raises unless the root folder is missing, a link, or a copy made by this script (which has a marker).

    Anything else in its place was not made by this script, so it is not deleted.
    """
    if is_link(root) or not os.path.lexists(root):
        return
    if not (root / MARKER_NAME).is_file():
        raise SyncError(
            f"{name}: {root} was not made by this script (it has no {MARKER_NAME}), so it is not replaced. "
            "Move or delete it, then run the command again"
        )


def write_incomplete_marker(root):
    """Marks a folder as this script's while it is not a complete copy, so it can be replaced next time."""
    (root / MARKER_NAME).write_text('{"mode": "incomplete"}\n', encoding="utf-8")


def remove_root(name, root):
    """Removes the root folder: a link by itself, or a copy made by this script (see check_root_replaceable).

    The marker of a copy is removed last. A removal can stop halfway, e.g. at a .dll that the running editor has loaded,
    and what is left must still be known as this script's, so that running the command again can finish it.
    If only the empty folder itself cannot be removed (e.g. it is the current folder of a terminal), the marker is put back.
    """
    try:
        if not is_link(root) and os.path.lexists(root):
            with os.scandir(root) as entries:
                for entry in entries:
                    if entry.name != MARKER_NAME:
                        remove_path(entry.path)
        remove_path(root)
    except OSError as error:
        if not is_link(root) and root.is_dir() and not (root / MARKER_NAME).is_file():
            write_incomplete_marker(root)
        raise SyncError(
            f"{name}: could not remove {root}: {error}\n"
            "A file in it may be in use. Close the Unreal editor and anything else that uses the folder (e.g. a terminal opened in it), then run the command again"
        )


def describe_path(path):
    """How a path that is about to be deleted is shown when asking: a link with its target, a folder, or a file."""
    if is_link(path):
        return f"{path} (a junction to {get_link_target(path) or 'an unknown folder'}; the folder it points to is kept)"
    if os.path.isdir(path):
        return f"{path} (a folder and everything in it)"
    return f"{path} (a file)"


def confirm_removal(name, paths, assume_yes):
    """Asks before deleting paths (to replace them), and raises if the answer is not yes. Asks nothing if paths is empty.

    Called before anything of this dependency is changed, so a refusal leaves it as it was.
    Dependencies that were synced earlier in the same run are not undone.
    """
    if len(paths) == 0 or assume_yes:
        return
    listing = "\n".join(f"  {describe_path(path)}" for path in paths)
    print(f"{name}: these will be deleted and replaced:\n{listing}", flush=True)
    # Not checked with isatty: Git Bash's terminal is a pipe to Python, but it can still be answered in
    try:
        answer = input("Delete and replace these? [y/N] ")
    except EOFError:
        raise SyncError(f"{name}: there is nothing to answer in, so nothing was deleted. Run the command again with --yes to delete them")
    if answer.strip().lower() not in ("y", "yes"):
        raise SyncError(f"{name}: nothing was deleted or changed")


def hash_tree(root):
    """A hash of every file under root (paths and contents), except the marker and the editor's build outputs."""
    digest = hashlib.sha256()
    files = []
    for directory, folders, names in os.walk(root):
        relative_dir = Path(directory).relative_to(root)
        if relative_dir == Path("."):
            folders[:] = [folder for folder in folders if folder not in GENERATED_DIRS]
            names = [name for name in names if name != MARKER_NAME]
        folders.sort()
        files += [(relative_dir / name).as_posix() for name in names]
    for relative_path in sorted(files):
        digest.update(relative_path.encode("utf-8") + b"\0")
        digest.update(hashlib.sha256((root / relative_path).read_bytes()).digest())
    return digest.hexdigest()


# --- Git ---


def run_git(args, cwd):
    result = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True)
    if result.returncode != 0:
        raise SyncError(f"git {' '.join(args)} failed:\n{result.stderr.strip()}")
    return result.stdout


def has_commit(repository, commit):
    result = subprocess.run(
        ["git", "cat-file", "-e", f"{commit}^{{commit}}"], cwd=repository, capture_output=True, text=True
    )
    return result.returncode == 0


def fetch(name, dep):
    """Clones the repository into .deps/<name> without its file contents (they are fetched when checked out), or fetches."""
    cache = CACHE_DIR / name
    if (cache / ".git").exists():
        print(f"{name}: fetching {dep['repo']}")
        run_git(["fetch", "--prune", "--tags", "origin"], cache)
    else:
        print(f"{name}: cloning {dep['repo']}")
        CACHE_DIR.mkdir(exist_ok=True)
        run_git(["clone", "--filter=blob:none", "--no-checkout", dep["repo"], str(cache)], PROJECT_DIR)
    return cache


def resolve_ref(cache, ref):
    """The commit of a branch (on the remote), a tag or a commit id."""
    for candidate in (f"origin/{ref}", ref):
        result = subprocess.run(
            ["git", "rev-parse", "--verify", "--quiet", f"{candidate}^{{commit}}"], cwd=cache, capture_output=True, text=True
        )
        if result.returncode == 0:
            return result.stdout.strip()
    raise SyncError(f'"{ref}" is not a branch, tag or commit of {cache.name}')


def list_files(repository):
    """The files of a working copy that git tracks or would track (ignored files, such as build outputs, are left out)."""
    output = run_git(["ls-files", "-z", "--cached", "--others", "--exclude-standard"], repository)
    return [path for path in output.split("\0") if path != "" and (repository / path).is_file()]


# --- Assembling ---


def assemble(name, dep, source, marker, assume_yes):
    """Copies the mappings from a working copy (the cache or a local one) into a fresh root folder."""
    root = get_root(name, dep)

    # Every mapping is checked before the old copy is removed, so a failure leaves it as it was
    files = list_files(source)
    copies = {}
    for mapping in load_mappings(name, dep, source):
        source_path = mapping["from"].strip("/")
        target = root / mapping["to"]
        if source_path in files:
            selected = {source_path: target}
        else:
            prefix = source_path + "/"
            selected = {path: target / path[len(prefix) :] for path in files if path.startswith(prefix)}
        if len(selected) == 0:
            raise SyncError(f'{name}: "{source_path}" has no files in {source}')
        copies.update(selected)

    check_root_replaceable(name, root)
    confirm_removal(name, [root] if os.path.lexists(root) else [], assume_yes)
    remove_root(name, root)
    root.mkdir(parents=True)
    # A marker first, so a copy that stops halfway is still known as this script's and can be replaced next time
    write_incomplete_marker(root)
    for path, destination in copies.items():
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source / path, destination)

    marker["hash"] = hash_tree(root)
    marker["syncedAt"] = datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds")
    with (root / MARKER_NAME).open("w", encoding="utf-8", newline="\n") as file:
        json.dump(marker, file, indent=2)
        file.write("\n")


def sync_from_lock(name, dep, lock, update, assume_yes):
    cache = CACHE_DIR / name
    entry = lock.get(name)
    is_new_entry = update or entry is None or entry.get("ref") != dep["ref"]
    if is_new_entry:
        cache = fetch(name, dep)
        entry = {"ref": dep["ref"], "commit": resolve_ref(cache, dep["ref"])}
    elif not (cache / ".git").exists() or not has_commit(cache, entry["commit"]):
        cache = fetch(name, dep)
        if not has_commit(cache, entry["commit"]):
            raise SyncError(f"{name}: the locked commit {entry['commit']} is not in {dep['repo']}")

    run_git(["checkout", "--force", "--detach", entry["commit"]], cache)
    marker = {"name": name, "mode": "lock", "source": dep["repo"], "ref": entry["ref"], "commit": entry["commit"]}
    assemble(name, dep, cache, marker, assume_yes)
    # Written only after the copy succeeded, so a commit that cannot be assembled never gets into the lock
    if is_new_entry:
        lock[name] = entry
        save_lock(lock)
    print(f"{name}: copied {entry['commit'][:12]} ({entry['ref']}) into {dep['root']}")


def sync_from_local(name, dep, source, assume_yes):
    commit = run_git(["rev-parse", "HEAD"], source).strip()
    dirty = run_git(["status", "--porcelain"], source).strip() != ""
    marker = {"name": name, "mode": "local", "source": str(source), "commit": commit, "dirty": dirty}
    assemble(name, dep, source, marker, assume_yes)
    state = " with uncommitted changes" if dirty else ""
    print(f"{name}: copied the working copy {source} ({commit[:12]}{state}) into {dep['root']}")


def link_to_local(name, dep, source, assume_yes):
    root = get_root(name, dep)
    mappings = load_mappings(name, dep, source)
    plugin = source / get_root_mapping(mappings)["from"]
    if not plugin.is_dir():
        raise SyncError(f"{name}: {plugin} is not a folder")

    # Only what this script made before is replaced in the working copy:
    # a junction to the same source folder, or a file that it copied and that nobody changed since.
    # What is already the same as what it would make is kept, whoever made it.
    # Everything is checked first, so a refusal leaves the working copy and the root as they were.
    linked_files = load_linked_files()
    links = []
    for mapping in mappings:
        if mapping["to"] == "":
            continue
        source_path = source / mapping["from"]
        if not source_path.exists():
            raise SyncError(f"{name}: {source_path} does not exist")
        destination = plugin / mapping["to"]
        if is_link(destination):
            is_owned = source_path.is_dir() and is_same_path(get_link_target(destination) or "", source_path)
            # Already the junction that would be made, so it is kept instead of being deleted and made again
            if is_owned:
                continue
        elif os.path.lexists(destination):
            are_files = source_path.is_file() and destination.is_file()
            # Already a copy of the same file, so it is kept instead of being deleted and copied again.
            # It does not matter who made it: another project linked to the same working copy has its own records
            if are_files and hash_file(source_path) == hash_file(destination):
                continue
            is_owned = are_files and linked_files.get(str(destination)) == hash_file(destination)
        else:
            is_owned = True
        if not is_owned:
            raise SyncError(
                f"{name}: {destination} was not made by this script (or was changed), so it is not replaced. "
                "Move or delete it, then run the command again"
            )
        links.append((source_path, destination))
    check_root_replaceable(name, root)
    is_root_linked = is_link(root) and is_same_path(get_link_target(root) or "", plugin)
    removals = [destination for _, destination in links if os.path.lexists(destination)]
    if os.path.lexists(root) and not is_root_linked:
        removals.append(root)
    confirm_removal(name, removals, assume_yes)

    # A file copied in this run is only known as this script's once the records are saved.
    # If the run stops before that, the files copied in it are removed again,
    # so the next run does not find unrecorded files that it refuses to replace.
    copied = []
    try:
        for source_path, destination in links:
            remove_path(destination)
            destination.parent.mkdir(parents=True, exist_ok=True)
            if source_path.is_dir():
                make_junction(destination, source_path)
            else:
                copied.append(destination)
                shutil.copy2(source_path, destination)
                linked_files[str(destination)] = hash_file(destination)
        save_linked_files(linked_files)
    except BaseException:
        for destination in copied:
            if os.path.lexists(destination) and not is_link(destination):
                destination.unlink()
        raise

    if not is_root_linked:
        remove_root(name, root)
        root.parent.mkdir(parents=True, exist_ok=True)
        make_junction(root, plugin)
    print(f"{name}: linked {dep['root']} to {plugin}")


def check(name, dep, lock):
    """Returns whether the root folder matches the lock, and prints why if not."""
    root = get_root(name, dep)
    if is_link(root):
        target = get_link_target(root) or "a local working copy"
        print(f"{name}: linked to {target}, so it cannot match the lock. Run Tools/sync_deps.py to copy the locked commit")
        return False
    marker_path = root / MARKER_NAME
    if not marker_path.is_file():
        print(f"{name}: {dep['root']} is not synced. Run Tools/sync_deps.py")
        return False
    with marker_path.open(encoding="utf-8") as file:
        marker = json.load(file)
    entry = lock.get(name)
    if entry is None:
        print(f"{name}: not in {LOCK_PATH.name}. Run Tools/sync_deps.py")
        return False
    if marker.get("mode") != "lock":
        print(f"{name}: copied from {marker.get('source')}, not from the lock. Run Tools/sync_deps.py")
        return False
    if marker.get("commit") != entry["commit"]:
        print(f"{name}: copied {marker.get('commit', '')[:12]}, but the lock is {entry['commit'][:12]}. Run Tools/sync_deps.py")
        return False
    if marker.get("hash") != hash_tree(root):
        print(f"{name}: files in {dep['root']} were changed after the copy. Run Tools/sync_deps.py")
        return False
    print(f"{name}: matches the lock ({entry['commit'][:12]})")
    return True


# --- Entry point ---


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--update", action="store_true", help='move the lock to the latest commit of "ref", then copy')
    mode.add_argument("--check", action="store_true", help="check that the copies match the lock (exit 1 if not)")
    mode.add_argument("--local", action="append", default=[], metavar="NAME=PATH", help="copy from a local working copy")
    mode.add_argument("--link", action="append", default=[], metavar="NAME=PATH", help="link to a local working copy")
    parser.add_argument("--yes", action="store_true", help="delete what the command replaces without asking")
    args = parser.parse_args()

    config = load_config()
    lock = load_lock()

    if args.check:
        matches = [check(name, dep, lock) for name, dep in config.items()]
        return 0 if all(matches) else 1

    local_sources = parse_sources(args.local, config)
    link_sources = parse_sources(args.link, config)
    for name, dep in config.items():
        if name in local_sources:
            sync_from_local(name, dep, local_sources[name], args.yes)
        elif name in link_sources:
            link_to_local(name, dep, link_sources[name], args.yes)
        elif len(local_sources) == 0 and len(link_sources) == 0:
            sync_from_lock(name, dep, lock, args.update, args.yes)
    print("If files were added or removed, regenerate the project files before building.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except SyncError as error:
        print(f"error: {error}", file=sys.stderr)
        sys.exit(1)
