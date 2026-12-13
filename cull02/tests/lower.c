/* Developer-only validation of the runtime transform on a private capture. */
#include <stdio.h>
#include <assert.h>
#include <stdint.h>
#include "cull02.h"

int main(void)
{
    uint32_t input[CULL02_SRC_BYTES / 4], output[CULL02_DST_BYTES / 4 + 2];
    uint32_t *out = output + 1;
    if (fread(input, 1, sizeof(input), stdin) != sizeof(input) || fgetc(stdin) != EOF)
        return 2;
    output[0] = output[CULL02_DST_BYTES / 4 + 1] = 0x9f97abcd;
    assert(!cull02_lower(input, sizeof(input)-4, out, CULL02_DST_BYTES));
    assert(!cull02_lower(input, sizeof(input), out, CULL02_DST_BYTES-4));
    assert(!cull02_lower(input, sizeof(input), input, sizeof(input)));
    input[2285] ^= 1;
    assert(!cull02_lower(input, sizeof(input), out, CULL02_DST_BYTES));
    input[2285] ^= 1;
    input[4000] ^= 1;
    assert(!cull02_lower(input, sizeof(input), out, CULL02_DST_BYTES));
    input[4000] ^= 1;
    if (!cull02_lower(input, sizeof(input), out, CULL02_DST_BYTES))
        return 3;
    assert(output[0] == 0x9f97abcd && output[CULL02_DST_BYTES / 4 + 1] == 0x9f97abcd);
    assert(!cull02_lower(out, CULL02_DST_BYTES, input, sizeof(input)));
    return fwrite(out, 1, CULL02_DST_BYTES, stdout) != CULL02_DST_BYTES;
}
