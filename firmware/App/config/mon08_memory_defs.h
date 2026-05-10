#ifndef memory_def_h
#define memory_def_h

//@brief Dumper entry for each memory area
typedef struct {
    const char* name;        //< Name of the memory area (for logging)
    uint16_t start_addr;     //< Start address of the memory area
    uint16_t length;         //< Length of the memory area
} memory_entry_t;

// MC68HC908QY4
memory_entry_t MC68HC908QY4_memory_map[] = {
        {"Flash memory",        0xEE00, 4096},
        {"Flash",               0xFFB0, 14},
        {"Flash",               0xFFC2, 14},
        {"User vectors",        0xFFD0, 48},
};

// MC68HC908RF2
memory_entry_t MC68HC908RF2_memory_map[] = {
        {"Flash",               0x7800, 2031},
        {"Flash vectors",       0xFFF2, 14},
};

#endif