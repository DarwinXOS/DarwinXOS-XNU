#!/usr/bin/env python3
"""Build CoreFoundation and Foundation (the Darling project's versions) into out/.
Run from the repository root, after libSystem and libobjc are built:  python3 -I userland/darwin/build.py"""
import concurrent.futures, glob, os, re, shutil, subprocess, sys

HERE = 'userland/darwin'
OUT = os.path.abspath('out')
D = OUT + '/darling'
WORK = OUT + '/darwin'
subprocess.run(['bash', HERE + '/fetch.sh', D], check=True)
SDK = D + '/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk'
CF = D + '/src/external/corefoundation'
FN = D + '/src/external/foundation'
EXT = D + '/src/external'
shutil.rmtree(WORK, ignore_errors=True)
for name in ('cf', 'fn', 'include/IOKit', 'patch'):
    os.makedirs(WORK + '/' + name)
# headers: follow the links, so that only real files are on the include path
subprocess.run(['cp', '-rL', EXT + '/IOKitUser/darling/include/IOKit/.', WORK + '/include/IOKit/'],
               stderr=subprocess.DEVNULL)
# constant strings (@"...") point at this class, so it must not be hidden
header = open(FN + '/src/NSStringInternal.h').read()
changed = header.replace('CF_PRIVATE\n@interface __NSCFConstantString',
                         '__attribute__((visibility("default")))\n@interface __NSCFConstantString')
assert changed != header, 'NSStringInternal.h changed, fix build.py'
open(WORK + '/patch/NSStringInternal.h', 'w').write(changed)

CLANG = 'clang -target x86_64-apple-macos10.15'.split()
resource = subprocess.run(['clang', '-print-resource-dir'], capture_output=True, text=True, check=True).stdout.strip()
COMMON = CLANG + ['-nostdinc', '-isystem', SDK + '/usr/include', '-isystem', resource + '/include',
    '-isystem', D + '/basic-headers', '-iframework', D + '/framework-include',
    '-iframework', D + '/framework-private-include', '-iframework', SDK + '/System/Library/Frameworks',
    '-I' + CF, '-I' + CF + '/include', '-I' + FN + '/src', '-I' + FN + '/include',
    '-fblocks', '-fconstant-cfstrings', '-fexceptions', '-fobjc-runtime=macosx-10.15', '-fno-stack-protector',
    '-DCF_BUILDING_CF', '-DDEPLOYMENT_TARGET_MACOSX=1', '-DU_SHOW_DRAFT_API=1', '-DU_SHOW_CPLUSPLUS_API=0',
    '-DINCLUDE_OBJC', '-DDISPATCH_SUPPORT=1', '-D__CONSTANT_CFSTRINGS__=1', '-D__CONSTANT_STRINGS__=1',
    '-DOBJC_OLD_DISPATCH_PROTOTYPES=1', '-DDARLING', '-idirafter', EXT + '/xnu/EXTERNAL_HEADERS',
    '-idirafter', D + '/src/include', '-idirafter', EXT + '/cctools/include', '-O1', '-w', '-Wno-int-conversion']
FOUNDATION = ['-UCF_BUILDING_CF', '-DNSBUILDINGFOUNDATION=1', '-I' + FN + '/include/Foundation',
    '-I' + EXT + '/darlingserver/include', '-I' + WORK + '/include',
    '-I' + D + '/src/frameworks/Carbon/OpenScripting/include', '-I' + EXT + '/copyfile',
    '-I' + EXT + '/libxml2/libxml2/include', '-I' + EXT + '/libxml2/Pregenerated Files/include']

def compile(job):
    source, out, extra = job
    flags = list(extra)
    if not source.endswith('.S'):
        flags += ['-include', CF + '/CoreFoundation_Prefix.h', '-include', CF + '/macros.h']
    language = ['-x', 'objective-c'] if source.endswith(('.c', '.m')) else []
    if source.startswith(FN) and source.endswith('.c') and not source.endswith('.tab.c'):
        language = []
    r = subprocess.run(COMMON + flags + language + ['-c', source, '-o', out], capture_output=True, text=True)
    return None if r.returncode == 0 else source + '\n' + r.stderr[:2000]

def build(folder, root, listing, extra):
    jobs = []
    for f in open(HERE + '/' + listing).read().split():
        jobs.append((root + '/' + f, WORK + '/' + folder + '/' + f.replace('/', '_') + '.o', extra))
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
        failed = [e for e in pool.map(compile, jobs) if e]
    if failed:
        sys.exit('%d files did not compile, first:\n%s' % (len(failed), failed[0]))
    print(folder, len(jobs), 'files compiled')
    return [j[1] for j in jobs]

cf_objects = build('cf', CF, 'cf-sources.txt', ['-iquote', WORK + '/patch', '-I' + WORK + '/patch'])
fn_objects = build('fn', FN, 'foundation-sources.txt', FOUNDATION)

LD = 'lld -flavor darwin -arch x86_64 -platform_version macos 10.15 10.15 -dylib'.split()
BASE = [OUT + '/libobjc.A.dylib', OUT + '/libSystem.B.dylib']
SMALL = CLANG + ['-ffreestanding', '-fno-stack-protector', '-fno-builtin', '-fobjc-runtime=macosx-10.15', '-O1', '-w']

def small(source, name):
    out = WORK + '/' + name + '.o'
    subprocess.run(SMALL + ['-c', source, '-o', out], check=True)
    return out

def placeholders(objects, libraries, name):
    """whatever is still undefined gets a placeholder: a function that says its name and stops"""
    r = subprocess.run(LD + ['--error-limit=0', '-o', WORK + '/probe'] + objects + libraries,
                       capture_output=True, text=True)
    missing = sorted(set(re.findall(r'undefined symbol: (\S+)', r.stderr)))
    code = ['extern int write(int, const void *, unsigned long); extern void exit(int);',
            'static void missing(const char *n) { const char *p = n; while (*p) p++; write(2, "missing: ", 9); '
            'write(2, n, p - n); write(2, "\\n", 1); exit(70); }']
    classes = []
    for i, s in enumerate(missing):
        if s.startswith('_OBJC_CLASS_$_'):
            classes.append(s[len('_OBJC_CLASS_$_'):])
        elif re.match(r'__?_?k[A-Z]|__xpc_(type|error)|_bootstrap_port$|_vm_page_size$|__dispatch_(main_q|source_type|'
                      r'queue_attr|data_)|_xmlFree$|_UCNV_', s):       # variables, not functions
            code.append('long d%d[512] __asm__("%s") = {0};' % (i, s))
        else:
            code.append('void f%d(void) __asm__("%s"); void f%d(void) { missing("%s"); }' % (i, s, i, s))
    open(WORK + '/%s-missing.c' % name, 'w').write('\n'.join(code) + '\n')
    open(WORK + '/%s-classes.m' % name, 'w').write(
        '__attribute__((objc_root_class)) @interface NSObject @end\n' +
        ''.join('@interface %s : NSObject @end\n@implementation %s @end\n' % (c, c) for c in classes))
    print(name, len(missing), 'placeholders')
    return [small(WORK + '/%s-missing.c' % name, name + '-missing'), small(WORK + '/%s-classes.m' % name, name + '-classes')]

# CoreFoundation, with the other names macOS gives to some of its functions
defined = set()
for line in subprocess.run(['llvm-nm', '-g', '--defined-only'] + cf_objects, capture_output=True, text=True,
                           check=True).stdout.split('\n'):
    p = line.split()
    if len(p) == 3:
        defined.add(p[2])
aliases = ['-alias', '_OBJC_CLASS_$___NSCFConstantString', '___CFConstantStringClassReference']
for line in open(CF + '/SymbolAliases'):
    p = line.split()
    if len(p) >= 2 and not line.startswith('#'):
        if p[0] in defined and p[1] not in defined:
            aliases += ['-alias', p[0], p[1]]
        elif p[1] in defined and p[0] not in defined:
            aliases += ['-alias', p[1], p[0]]
tables = []
for section, f in (('__csbitmaps', 'CFCharacterSetBitmaps.bitmap'), ('__properties', 'CFUniCharPropertyDatabase.data'),
                   ('__data', 'CFUnicodeData-L.mapping')):
    tables += ['-sectcreate', '__UNICODE', section, CF + '/' + f]
F = '/System/Library/Frameworks'
cf_link = aliases + tables + [small(HERE + '/init.c', 'init')] + cf_objects
extra = placeholders(cf_link, BASE, 'CoreFoundation')
subprocess.run(LD + ['-install_name', F + '/CoreFoundation.framework/Versions/A/CoreFoundation',
                     '-o', OUT + '/CoreFoundation'] + cf_link + extra + BASE, check=True)
libraries = [OUT + '/CoreFoundation'] + BASE
extra = placeholders(fn_objects, libraries, 'Foundation')
subprocess.run(LD + ['-install_name', F + '/Foundation.framework/Versions/C/Foundation',
                     '-o', OUT + '/Foundation'] + fn_objects + extra + libraries, check=True)
