p = 'darwin-xnu-build/build.sh'
s = open(p).read()
assert 'patches() {\n' in s, 'build script changed'
add = """    f="${WORK_DIR}/xnu/pexpert/gen/kcformat.c"
    grep -q 'KCFormatDynamic;' "$f" || { echo "source line not found"; exit 1; }
    sed -i '' 's/KCFormatDynamic;/KCFormatStatic;/' "$f"
    echo "DARWINX patch applied"
    cat "$GITHUB_WORKSPACE/hr_stubs.c" >> "${WORK_DIR}/xnu/osfmk/prng/prng_random.c"
    echo "DARWINX test stubs added"
    cat "$GITHUB_WORKSPACE/hr_platform.cpp" >> "${WORK_DIR}/xnu/iokit/Kernel/IOPlatformExpert.cpp"
    python3 "$GITHUB_WORKSPACE/hr_config.py" "${WORK_DIR}/xnu/iokit/KernelConfigTables.cpp"
    echo "DARWINX platform driver added"
    python3 "$GITHUB_WORKSPACE/hr_fixes.py" "${WORK_DIR}/xnu"
    echo "DARWINX boot fixes applied"
    ( cd "$GITHUB_WORKSPACE" && python3 hr_hfs.py hfs "${WORK_DIR}/xnu" )
    echo "DARWINX HFS+ added"
    python3 "$GITHUB_WORKSPACE/hr_pthread.py" "$GITHUB_WORKSPACE/libpthread" "${WORK_DIR}/xnu"
    python3 "$GITHUB_WORKSPACE/hr_pt_fix.py" "${WORK_DIR}/xnu/bsd/pthread"
    echo "DARWINX pthread added"
    drv=$(find "$GITHUB_WORKSPACE/.." -path '*/work' -prune -o -name add_to_xnu.py -print | head -n 1)
    [ -n "$drv" ] || { echo "DARWINX error: add_to_xnu.py is not in the repository"; exit 1; }
    python3 "$drv" "${WORK_DIR}/xnu"
"""
open(p, 'w').write(s.replace('patches() {\n', 'patches() {\n' + add, 1))
