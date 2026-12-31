/* a bigger C program: startup functions, two libraries, pointers in data, malloc, printf */
typedef unsigned long size_t;
extern int printf(const char *, ...), snprintf(char *, size_t, const char *, ...), strcmp(const char *, const char *);
extern void *malloc(size_t), *realloc(void *, size_t), free(void *);
extern const char *greet_state(void);
extern int greet_number;

static int started;
static int *number = &greet_number;                   /* a pointer to another library, stored in data */
static const char *names[] = { "one", "two", "three" }; /* pointers that must be moved with the program */
__attribute__((constructor)) static void start(void) { started = 1; }

static int failures;
static void check(int ok, const char *what) {
    if (!ok) { printf("demo: FAILED %s\n", what); failures++; }
}

int main(int argc, char **argv) {
    check(started == 1, "program startup function");
    check(strcmp(greet_state(), "ready") == 0, "library startup function");
    check(*number + 1 == 42, "data from a library");
    check(strcmp(names[argc + 1], "three") == 0, "pointers in data");

    char *big = malloc(3000000);
    check(big != 0, "malloc");
    big[2999999] = 7;
    big = realloc(big, 5000000);
    check(big && big[2999999] == 7, "realloc");
    free(big);

    char text[64];
    snprintf(text, sizeof text, "%d %5s|%-3c|%04x %lu %s", -12, "ab", 'z', 255, 1234567890123UL, names[0]);
    check(strcmp(text, "-12    ab|z  |00ff 1234567890123 one") == 0, "printf formats");

    if (!failures) printf("demo: all tests passed: %s\n", argv[0]);
    return failures;
}
