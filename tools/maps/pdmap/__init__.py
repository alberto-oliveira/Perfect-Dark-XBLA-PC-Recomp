"""pdmap: read and write Perfect Dark stage files (bg, tiles, pads, setup).

The formats are the N64 ones (see docs/research/stage-files.md). The XBLA
archive stores them without Rare's rzip compression: the archive's own LZX
layer replaces it, so these modules read and write plain, uncompressed files.
"""
