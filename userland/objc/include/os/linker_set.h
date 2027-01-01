#pragma once
#define LINKER_SET_ENTRY(set, sym) static const void *__linker_set_##sym __attribute__((used, section("__DATA," #set))) = &sym
/* the set name is given as a string; only one set is used, so look it up by its section symbols */
extern const void *__objc_linker_set_start[] __asm__("section$start$__DATA$__objc_dupclass");
extern const void *__objc_linker_set_stop[] __asm__("section$end$__DATA$__objc_dupclass");
#define LINKER_SET_FOREACH(var, type, set) for (var = (type)__objc_linker_set_start; var < (type)__objc_linker_set_stop; var++)
