/* DarwinX Foundation: only NSLog so far. Our own code, not Apple's. */
#include <objc/runtime.h>
#include <objc/message.h>

extern int snprintf(char *, unsigned long, const char *, ...);
extern long write(int, const void *, unsigned long);
extern unsigned long strlen(const char *);
extern char *__progname;

static void out(const char *s) { write(2, s, strlen(s)); }

static void object(id o) {
    if (!o) { out("(null)"); return; }
    id text = ((id (*)(id, SEL))objc_msgSend)(o, sel_registerName("description"));
    if (text && class_respondsToSelector(object_getClass(text), sel_registerName("UTF8String")))
        out(((const char *(*)(id, SEL))objc_msgSend)(text, sel_registerName("UTF8String")));
    else {                                      /* NSObject has no text of its own without CoreFoundation */
        char line[128];
        snprintf(line, sizeof line, "<%s: %p>", object_getClassName(o), (void *)o);
        out(line);
    }
}

void NSLog(id format, ...) {
    __builtin_va_list ap;
    __builtin_va_start(ap, format);
    const char *f = ((const char *(*)(id, SEL))objc_msgSend)(format, sel_registerName("UTF8String"));
    out(__progname);
    out(": ");
    while (*f) {
        if (*f != '%') {
            const char *end = f;
            while (*end && *end != '%') end++;
            write(2, f, end - f);
            f = end;
            continue;
        }
        char spec[32], text[256];
        int n = 0, wide = 0;
        spec[n++] = *f++;
        while (*f && n < 30) {                              /* flags, width, precision, size */
            char c = *f;
            if (c == 'l' || c == 'z' || c == 'q') wide = 1;
            if (!(c == '-' || c == '+' || c == ' ' || c == '#' || c == '.' || (c >= '0' && c <= '9') ||
                  c == 'l' || c == 'z' || c == 'q' || c == 'h')) break;
            spec[n++] = c == 'q' ? 'l' : c;
            f++;
        }
        if (!*f) break;
        char c = *f++;
        spec[n++] = c;
        spec[n] = 0;
        if (c == '@') object(__builtin_va_arg(ap, id));
        else if (c == '%') out("%");
        else if (c == 'f' || c == 'g' || c == 'e') { (void)__builtin_va_arg(ap, double); out("<number>"); }
        else {
            if (c == 's' || c == 'p') snprintf(text, sizeof text, spec, __builtin_va_arg(ap, void *));
            else if (wide) snprintf(text, sizeof text, spec, __builtin_va_arg(ap, long));
            else snprintf(text, sizeof text, spec, __builtin_va_arg(ap, int));
            out(text);
        }
    }
    out("\n");
    __builtin_va_end(ap);
}
