#include "../native/vm.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    FILE *file = fopen(argv[1], "rb");
    if (!file) return 1;
    long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    uint8_t *buffer = length > 0 && fseek(file, 0, SEEK_SET) == 0 ? malloc(length) : NULL;
    int result = 1;
    if (buffer && fread(buffer, 1, length, file) == (size_t)length)
        result = cqj_run_bytecode(buffer, length);
    free(buffer);
    fclose(file);
    return result;
}
