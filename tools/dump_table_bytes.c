#include <stdio.h>
#include <stdint.h>
#ifndef IMPL_PATH
#error IMPL_PATH
#endif
#include IMPL_PATH
int main(void) {
    fwrite(keymaps, 1, sizeof(keymaps), stdout);
    return 0;
}
