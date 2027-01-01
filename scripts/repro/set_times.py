#!/usr/bin/env python3
"""Sets the modification time of every file and directory under the given paths to SOURCE_DATE_EPOCH.

gzip writes a file's time into its header and mklittlefs writes it into the filesystem image, so without this
the time of the checkout or of the web build ends up in the release. Does nothing when SOURCE_DATE_EPOCH is not
set, so a build on a desk is as before.

Usage: scripts/repro/set_times.py PATH...
"""
import os
import sys


def main(paths):
    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if not epoch:
        return
    when = int(epoch)
    for top in paths:
        os.utime(top, (when, when))
        for directory, subdirectories, files in os.walk(top):
            for name in subdirectories + files:
                os.utime(os.path.join(directory, name), (when, when), follow_symlinks=False)


if __name__ == "__main__":
    main(sys.argv[1:])
