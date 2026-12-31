/* a dynamic program: the kernel loads dyld, and dyld calls main */
#include "sys.h"
__attribute__((section(".text.start"))) int main(int argc, char **argv) {
    say("Hello from a dynamic program!\n");
    if (argc > 0) {
        say("argv[0] = ");
        say(argv[0]);
        say("\n");
    }
    return 0;
}
