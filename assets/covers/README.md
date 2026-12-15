# Game cover assets

The ROM scanner computes CRC32 for each supported ROM and assigns the optional cover path:

    game:/covers/<CRC32>.dds

Use eight uppercase hexadecimal digits, for example CBF43926.dds. Use DXT1/BC1 DDS, preferably 320x224 for a game preview. The file is optional; if it is absent or invalid the menu displays a placeholder. The ROM scanner never assumes a region, revision, or title from a cover filename.
