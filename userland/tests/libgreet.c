/* a library that needs another library (libSystem) and has a startup function */
extern char *strdup(const char *);
static char *word;
__attribute__((constructor)) static void start(void) { word = strdup("ready"); }
const char *greet_state(void) { return word ? word : "not started"; }
int greet_number = 41;
