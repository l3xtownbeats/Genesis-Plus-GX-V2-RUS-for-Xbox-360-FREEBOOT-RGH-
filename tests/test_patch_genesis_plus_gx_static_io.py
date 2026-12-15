import importlib.util
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MODULE_PATH = ROOT / "tools" / "patch_genesis_plus_gx_static_io.py"
SPEC = importlib.util.spec_from_file_location("patch_static_io", MODULE_PATH)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class StaticCoreIoPatchTests(unittest.TestCase):
    def fixture(self):
        slash = chr(92)
        lines = [
            "BEFORE",
            MODULE.START.rstrip("\n"),
            "SOURCES_C += " + slash,
            "    $(LIBRETRO_COMM_DIR)/streams/file_stream.c " + slash,
            "    $(LIBRETRO_COMM_DIR)/streams/file_stream_transforms.c " + slash,
            "    $(LIBRETRO_COMM_DIR)/compat/compat_strl.c " + slash,
            "    $(LIBRETRO_COMM_DIR)/compat/compat_posix_string.c " + slash,
            "    $(LIBRETRO_COMM_DIR)/file/file_path.c " + slash,
            "    $(LIBRETRO_COMM_DIR)/lists/string_list.c",
            "",
            "ifneq (,$(findstring uwp,$(PlatformSuffix)))",
            "SOURCES_CXX += uwp.c",
            "else",
            "SOURCES_C += $(LIBRETRO_COMM_DIR)/vfs/vfs_implementation.c",
            "endif",
            "",
            "ifeq ($(HAVE_CDROM), 1)",
            "SOURCES_C += cdrom.c",
            "endif",
            "endif",
            "",
            "SOURCES_C += " + slash,
            "             $(LIBRETRO_DEPS_DIR)/zlib-1.2.11/adler32.c",
            "AFTER",
        ]
        return "\n".join(lines) + "\n"

    def test_removes_only_outer_guard_and_keeps_nested_guards(self):
        fixture = self.fixture()
        once = MODULE.patch_makefile(fixture)
        twice = MODULE.patch_makefile(once)
        self.assertEqual(once, twice)
        self.assertIn(MODULE.MARKER, once)
        self.assertNotIn(MODULE.START, once)
        self.assertIn("ifneq (,$(findstring uwp,$(PlatformSuffix)))", once)
        self.assertIn("ifeq ($(HAVE_CDROM), 1)", once)
        self.assertIn("SOURCES_C += " + chr(92) + "\n             $(LIBRETRO_DEPS_DIR)/zlib", once)
        self.assertEqual(once.count("streams/file_stream.c"), 1)

    def test_patches_memmap_for_xenon_idempotently(self):
        fixture = MODULE.MEMMAP_OLD + "\n/* No mman available */\n#elif defined(_WIN32)\n#include <windows.h>\n#else\n#define HAVE_MMAN\n#include <sys/mman.h>\n#endif\n"
        once = MODULE.patch_memmap(fixture)
        twice = MODULE.patch_memmap(once)
        self.assertEqual(once, twice)
        self.assertIn("__LIBXENON__", once)
        self.assertIn(MODULE.MEMMAP_MARKER, once)
        self.assertIn("sys/mman.h", once)

    def test_missing_guards_are_rejected(self):
        with self.assertRaises(ValueError):
            MODULE.patch_makefile("SOURCES_C += only-core.c\n")
        with self.assertRaises(ValueError):
            MODULE.patch_memmap("#if defined(_WIN32)\n#endif\n")


if __name__ == "__main__":
    unittest.main()
