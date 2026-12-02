#include "stub/qmk.h"
#include <stdio.h>
int main(void){
    printf("VIM_G_UPPER=0x%04X VIM_VIS_G=0x%04X VIM_VIS_Y=0x%04X VIM_PASSTHRU=0x%04X\n",
           VIM_G_UPPER, VIM_VIS_G, VIM_VIS_Y, VIM_PASSTHRU);
    return 0;
}
