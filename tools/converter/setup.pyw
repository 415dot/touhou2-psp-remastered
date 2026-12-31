"""Opens the converter's window. The Windows program is built from this file."""

import multiprocessing
import sys

from th02convert.__main__ import main

# Processes that help with the music load this file, too.
if __name__ == "__main__":
    multiprocessing.freeze_support()
    sys.exit(main())
