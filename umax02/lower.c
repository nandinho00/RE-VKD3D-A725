#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "umax02.h"
int main(int argc,char **argv)
{
    uint32_t in[65536], out[65536+128];
    size_t n, bytes = fread(in,1,sizeof(in),stdin);
    if (argc != 3 || !umax02_lower(in, bytes, argv[1][0]=='l',argv[2][0]=='p', out,&n))
        return 1;
    return fwrite(out,1,n,stdout)!=n;
}
