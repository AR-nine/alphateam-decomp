"""Read-only release check for the index and commits that would be pushed."""
from pathlib import PurePosixPath
import subprocess
import sys


def git(*args):
    return subprocess.check_output([sys.argv[1] if len(sys.argv)>1 else "git", *args]).decode("utf8").strip()


def main():
    if git("branch", "--show-current") != "main":
        raise SystemExit("Expected branch main")
    remote = git("remote", "get-url", "--push", "origin")
    if not remote.endswith("/alphateam-decomp.git") and not remote.endswith("/alphateam-decomp"):
        raise SystemExit("Check origin URL before publishing")
    paths = set(git("ls-files", "-z").split("\0"))
    paths.update(git("log", "--format=", "--name-only", "-z", "origin/main..HEAD").split("\0"))
    excluded = set(".pac .dds .fin .puz .bmp .tga .png .avi .exe .dll .wav .cache .dat .zip .iso .cab .env".split())
    for name in sorted(paths - {""}):
        path = PurePosixPath(name.lower())
        if (path.suffix in excluded or path.name in {"save.json", "save.json.tmp"}
                or path.parts[0] in {"alphateam-decomp", "build", "extracted_game", "disc"}):
            raise SystemExit("Unexpected release file: " + name)
    print("Release paths checked. Local and upstream counts:", git("rev-list", "--left-right", "--count", "main...origin/main"))


if __name__ == "__main__":
    main()
