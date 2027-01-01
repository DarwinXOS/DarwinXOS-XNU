/* how the compiler lays out a constant @"..." string */
typedef struct {
    void *isa;
    unsigned long flags;
    const void *data;                   /* bytes, or 16-bit units if flags has 0x10 */
    long length;
} constant_string;
