/* hash_keymaps.c — 验证优化前后 keymap 字节完全一致。 */
#include <stdio.h>
#include <stdint.h>
#ifndef IMPL_PATH
#error IMPL_PATH
#endif
#include IMPL_PATH

int main(void) {
    const unsigned char *p = (const unsigned char *)keymaps;
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < sizeof(keymaps); i++) { h ^= p[i]; h *= 1099511628211ULL; }
    printf("%zu bytes  fnv1a64=%016llx\n", sizeof(keymaps), (unsigned long long)h);
    return 0;
}
