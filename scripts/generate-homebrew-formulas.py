#!/usr/bin/env python3
"""Generate the two tap Formulas for the exact staged Rogue 5.4 release archive."""
import argparse
import hashlib
from pathlib import Path
import re
import tarfile

FORMULAS = {"rogue54.rb": "rogue.rb.in",
            "rogue54-wizard.rb": "rogue-wizard.rb.in"}
ASSET = "rogue-src.tar.gz"
ROOT = "Rogue54_JEC/homebrew/templates/"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repository", required=True, help="GitHub owner/repository")
    parser.add_argument("--tag", required=True, help="Exact prospective release tag, e.g. v001")
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    if not re.fullmatch(r"v[0-9]{3}", args.tag, re.ASCII):
        parser.error("tag must be v followed by three decimal digits")
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9_.-]+",
                        args.repository, re.ASCII) or args.repository.split("/")[1] in (".", ".."):
        parser.error("repository must be a GitHub owner/repository name")
    if args.source.name != ASSET or not args.source.is_file():
        parser.error(f"source must be the staged {ASSET}")

    # Do not hash a regenerated tarball or substitute a GitHub auto-generated archive.
    sha256 = hashlib.sha256(args.source.read_bytes()).hexdigest()
    homepage = f"https://github.com/{args.repository}"
    values = {
        "@HOMEPAGE@": homepage,
        "@SOURCE_URL@": f"{homepage}/releases/download/{args.tag}/{ASSET}",
        "@VERSION@": f"5.4jec.{args.tag[1:]}",
        "@SHA256@": sha256,
    }
    rendered = {}
    try:
        with tarfile.open(args.source, "r:gz") as source:
            for filename in FORMULAS:
                # Use the templates INSIDE the staged tarball, not another branch
                # or the runner's working directory. Never extract arbitrary paths.
                name = ROOT + FORMULAS[filename]
                members = [m for m in source.getmembers() if m.name == name]
                if len(members) != 1 or not members[0].isfile() or members[0].size > 65536:
                    raise ValueError(f"invalid or missing archive template: {name}")
                template = source.extractfile(members[0]).read().decode("utf-8")
                for token, value in values.items():
                    if template.count(token) != 1:
                        raise ValueError(f"{filename}: expected exactly one {token}")
                    template = template.replace(token, value)
                if re.search(r"@[A-Z_]+@", template):
                    raise ValueError(f"{filename}: unresolved placeholder")
                rendered[filename] = template
    except (ValueError, OSError, tarfile.TarError) as exc:
        parser.error(str(exc))

    args.output_dir.mkdir(parents=True, exist_ok=True)
    for filename, template in rendered.items():
        (args.output_dir / filename).write_text(template, encoding="utf-8")
        print(f"Generated {args.output_dir / filename}")
    print(f"Source SHA-256: {sha256}")
    print(f"Formula source URL: {values['@SOURCE_URL@']}")
    print("Publish the draft Release before updating homebrew-game.")


if __name__ == "__main__":
    main()
