"""Compile and exercise the real VRAM block allocator on the host."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def allocator_source():
    source = (ROOT / 'src/texture_manager.c').read_text()
    structure = source[source.index('struct SVramBlock {'):source.index('static struct SVramBlock * __head')]
    start = source.index('static inline struct SVramBlock *\n_blockCreate')
    functions = source[start:source.index('// Public functions', start)]
    start = source.index('void texture_manager_free(')
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return structure + '\nstatic struct SVramBlock *__head;\n' + functions + '\n' + source[start:end]


HARNESS = r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
typedef struct { unsigned int Vram, VramClut; } GSSURFACE;
static unsigned int align_to_page(unsigned int value) { return (value + 8191) & ~8191; }
static void athena_mem_unregister_texture(GSSURFACE *texture) { (void)texture; }
__ALLOCATOR__
#define CAPACITY (256u * 1024u)
static int partition(void) {
    unsigned int cursor = 0;
    struct SVramBlock *previous = NULL;
    for (struct SVramBlock *block = __head; block; block = block->pNext) {
        if (block->pPrev != previous || block->iStart != cursor || !block->iSize) {
            fprintf(stderr, "VRAM partition broken: expected offset %u, got %u (%u bytes)\n",
                    cursor, block->iStart, block->iSize);
            return 1;
        }
        cursor += block->iSize;
        previous = block;
    }
    if (cursor != CAPACITY) { fprintf(stderr, "VRAM capacity changed: %u\n", cursor); return 1; }
    return 0;
}
int main(int argc, char **argv) {
    GSSURFACE textures[4] = {{0}};
    __head = _blockCreate(0, CAPACITY);
    struct SVramBlock *prefix = _blockAlloc(1024, false);
    prefix->tex = &textures[0];
    struct SVramBlock *target = _blockAlloc(128 * 1024, true);
    target->tex = &textures[1]; target->bLocked = 1;
    if (argc < 2 || argv[1][0] == 's') return partition();
    struct SVramBlock *palette = _blockAlloc(1024, false);
    palette->tex = &textures[2]; palette->bLocked = 1;
    const unsigned int palette_start = palette->iStart;
    texture_manager_free(&textures[0]); texture_manager_free(&textures[1]);
    if (partition()) return 1;
    for (int pass = 0; pass < 100; pass++) {
        target = _blockAlloc(128 * 1024, true);
        target->tex = &textures[1]; target->bLocked = 1;
        if (partition()) return 1;
        if (target->iStart < palette_start + palette->iSize && target->iStart + target->iSize > palette_start) {
            fprintf(stderr, "Render target overlaps a locked palette\n"); return 1;
        }
        texture_manager_free(&textures[1]);
        if (partition()) return 1;
    }
    texture_manager_free(&textures[2]);
    if (partition() || __head->pNext || __head->iSize != CAPACITY) return 1;
    return 0;
}
'''


class VramAllocatorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which('gcc') or shutil.which('clang')
        if not compiler:
            raise unittest.SkipTest('A host C compiler is required')
        cls.directory = tempfile.TemporaryDirectory()
        directory = pathlib.Path(cls.directory.name)
        c = directory / 'vram.c'
        c.write_text(HARNESS.replace('__ALLOCATOR__', allocator_source()).replace('#include <stdint.h>', '#include <stdint.h>\n#include <stdbool.h>'))
        cls.binary = directory / 'vram.exe'
        subprocess.run([compiler, '-std=c99', '-O2', str(c), '-o', str(cls.binary)], check=True, capture_output=True)

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def run_case(self, case):
        result = subprocess.run([str(self.binary), case], capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_page_alignment_preserves_the_order_and_extent_of_the_free_list(self):
        self.run_case('split')

    def test_repeated_pause_target_allocation_cannot_overlap_a_locked_palette(self):
        self.run_case('repeat')


if __name__ == '__main__':
    unittest.main()
