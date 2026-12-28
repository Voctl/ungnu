#!/bin/sh
# tests/run.sh - test driver for make test.
# See LICENSE file for copyright and license details.
set -u

cd "$(dirname "$0")/.." || exit 1

UNGNU=${UNGNU:-./ungnu}
CASES=tests/cases
EXPECTED=tests/expected
OUT=tests/out

rm -rf "$OUT"
mkdir -p "$OUT"

pass=0
fail=0

ok() {
	pass=$((pass + 1))
}

bad() {
	fail=$((fail + 1))
	echo "FAIL: $*"
}

check_case() {
	name=$1
	file=$2
	want=$3

	"$UNGNU" --check "$CASES/$file" > "$OUT/$name.check" 2> "$OUT/$name.err"
	got=$?
	if [ "$got" -ne "$want" ]; then
		bad "$name: --check exit $got, expected $want"
		return
	fi
	if [ -s "$OUT/$name.err" ]; then
		bad "$name: unexpected stderr: $(cat "$OUT/$name.err")"
		return
	fi
	if ! diff -u "$EXPECTED/$name.check" "$OUT/$name.check" > "$OUT/$name.diff"; then
		bad "$name: --check output differs"
		sed 's/^/    /' "$OUT/$name.diff"
		return
	fi
	ok
}

error_case() {
	name=$1
	file=$2

	"$UNGNU" --check "$CASES/$file" > "$OUT/$name.out" 2> "$OUT/$name.err"
	got=$?
	good=1
	if [ "$got" -ne 2 ]; then
		bad "$name: exit $got, expected 2"
		good=0
	fi
	if [ -s "$OUT/$name.out" ]; then
		bad "$name: unexpected output on stdout"
		good=0
	fi
	if ! cmp -s "$EXPECTED/$name.err" "$OUT/$name.err"; then
		bad "$name: stderr differs"
		diff -u "$EXPECTED/$name.err" "$OUT/$name.err" | sed 's/^/    /'
		good=0
	fi
	if [ "$good" -eq 1 ]; then
		ok
	fi
}

transform_case() {
	name=$1
	file=$2
	fixed=$3
	diffexp=$4

	cp "$CASES/$file" "$OUT/$name.orig"
	"$UNGNU" --diff "$CASES/$file" > "$OUT/$name.diff" 2> "$OUT/$name.diff.err"
	got=$?
	if [ "$got" -ne 0 ] || [ -s "$OUT/$name.diff.err" ]; then
		bad "$name: --diff exit $got or stderr"
		return
	fi
	if ! cmp -s "$CASES/$file" "$OUT/$name.orig"; then
		bad "$name: --diff modified the source"
		return
	fi
	if [ -s "$OUT/$name.diff" ]; then
		bad "$name: unsafe transformation produced a diff"
		return
	fi

	cp "$CASES/$file" "$OUT/$name.fix"
	"$UNGNU" --fix "$OUT/$name.fix" > "$OUT/$name.fix.out" 2> "$OUT/$name.fix.err"
	got=$?
	if [ "$got" -ne 0 ] || [ -s "$OUT/$name.fix.out" ] || [ -s "$OUT/$name.fix.err" ]; then
		bad "$name: --fix exit $got or unexpected output"
		return
	fi
	if ! cmp -s "$CASES/$file" "$OUT/$name.fix"; then
		bad "$name: unsafe transformation modified the source"
		return
	fi

	"$UNGNU" --diff "$OUT/$name.fix" > "$OUT/$name.again.diff" 2>&1
	got=$?
	if [ "$got" -ne 0 ] || [ -s "$OUT/$name.again.diff" ]; then
		bad "$name: second --diff was not clean"
		return
	fi
	if ! cmp -s "$CASES/$file" "$OUT/$name.fix"; then
		bad "$name: --diff touched the fixed file"
		return
	fi

	ok
}

check_case gnu_functions gnu_functions.c 1
check_case gnu_headers gnu_headers.c 1
check_case bsd_extensions bsd_extensions.c 1
check_case posix posix.c 0
check_case linux linux.c 1
check_case comments_strings comments_strings.c 0
check_case escapes escapes.c 0
check_case macro_defs macro_defs.c 1
check_case conditionals conditionals.c 1
check_case false_positives false_positives.c 0
check_case clean clean.c 0
check_case transform_expect transform_expect.c 1
check_case guarded.h guarded.h 1
check_case expect_preproc expect_preproc.c 1

error_case invalid_unterminated_comment invalid_unterminated_comment.c
error_case invalid_unterminated_string invalid_unterminated_string.c
error_case invalid_char invalid_char.c

transform_case transform_expect transform_expect.c transform_expect.fixed.c transform_expect.diff
transform_case conditionals conditionals.c conditionals.fixed.c conditionals.diff
transform_case guarded guarded.h guarded.fixed.h guarded.diff

# a call containing preprocessor directives is reported but never rewritten
cp "$CASES/expect_preproc.c" "$OUT/expect_preproc.fix"
if "$UNGNU" --fix "$OUT/expect_preproc.fix" > "$OUT/expect_preproc.out" 2>&1 &&
   [ ! -s "$OUT/expect_preproc.out" ] &&
   cmp -s "$CASES/expect_preproc.c" "$OUT/expect_preproc.fix"; then
	ok
else
	bad "expect_preproc: --fix rewrote a call containing directives"
fi

# report output
"$UNGNU" --report "$CASES/report.c" > "$OUT/report.report" 2> "$OUT/report.err"
got=$?
if [ "$got" -eq 0 ] && [ ! -s "$OUT/report.err" ] &&
   cmp -s "$EXPECTED/report.report" "$OUT/report.report"; then
	ok
else
	bad "report: --report output or status differs"
	diff -u "$EXPECTED/report.report" "$OUT/report.report" | sed 's/^/    /'
fi

# command line handling
if "$UNGNU" --version > "$OUT/version.out" 2> "$OUT/version.err" &&
   [ "$(cat "$OUT/version.out")" = "ungnu 0.1.0" ] && [ ! -s "$OUT/version.err" ]; then
	ok
else
	bad "version: unexpected output or status"
fi

if "$UNGNU" --help > "$OUT/help.out" 2> "$OUT/help.err" &&
   [ ! -s "$OUT/help.err" ] && grep -q '^usage: ungnu --check' "$OUT/help.out"; then
	ok
else
	bad "help: unexpected output or status"
fi

"$UNGNU" > "$OUT/noargs.out" 2> "$OUT/noargs.err"
got=$?
if [ "$got" -eq 2 ] && [ ! -s "$OUT/noargs.out" ] &&
   grep -q 'no action specified' "$OUT/noargs.err"; then
	ok
else
	bad "no arguments: exit $got"
fi

"$UNGNU" --check > "$OUT/nofiles.out" 2> "$OUT/nofiles.err"
got=$?
if [ "$got" -eq 2 ] && [ ! -s "$OUT/nofiles.out" ] &&
   grep -q 'no input files' "$OUT/nofiles.err"; then
	ok
else
	bad "no input files: exit $got"
fi

"$UNGNU" --bogus > "$OUT/bogus.out" 2> "$OUT/bogus.err"
got=$?
if [ "$got" -eq 2 ] && grep -q 'unknown option: --bogus' "$OUT/bogus.err"; then
	ok
else
	bad "unknown option: exit $got"
fi

"$UNGNU" --check --fix "$CASES/clean.c" > "$OUT/conflict.out" 2> "$OUT/conflict.err"
got=$?
if [ "$got" -eq 2 ] && grep -q 'only one action' "$OUT/conflict.err"; then
	ok
else
	bad "conflicting actions: exit $got"
fi

"$UNGNU" --check "$OUT/does-not-exist.c" > "$OUT/missing.out" 2> "$OUT/missing.err"
got=$?
if [ "$got" -eq 2 ] && [ ! -s "$OUT/missing.out" ] &&
   grep -q "ungnu: $OUT/does-not-exist.c:" "$OUT/missing.err"; then
	ok
else
	bad "missing file: exit $got"
fi

if "$UNGNU" --check -- "$CASES/clean.c" > "$OUT/dashdash.out" 2> "$OUT/dashdash.err" &&
   [ ! -s "$OUT/dashdash.out" ] && [ ! -s "$OUT/dashdash.err" ]; then
	ok
else
	bad "-- does not end option parsing"
fi

: > "$OUT/empty.c"
if "$UNGNU" --check "$OUT/empty.c" > "$OUT/empty.check" 2> "$OUT/empty.err" &&
   [ ! -s "$OUT/empty.check" ] && [ ! -s "$OUT/empty.err" ]; then
	ok
else
	bad "empty file: unexpected --check result"
fi
if "$UNGNU" --report "$OUT/empty.c" > "$OUT/empty.report" 2>&1 &&
   grep -q '^tests/out/empty.c: 0 findings, 0 portability issues' "$OUT/empty.report"; then
	ok
else
	bad "empty file: unexpected --report result"
fi

# --fix leaves a clean file byte-for-byte untouched
cp "$CASES/clean.c" "$OUT/untouched.c"
before=$(cksum < "$OUT/untouched.c")
if "$UNGNU" --fix "$OUT/untouched.c" > "$OUT/untouched.out" 2>&1 && [ ! -s "$OUT/untouched.out" ] &&
   [ "$before" = "$(cksum < "$OUT/untouched.c")" ] &&
   [ -z "$(ls "$OUT" | grep '\.ungnu\.')" ]; then
	ok
else
	bad "clean file was modified or a temporary file was left behind"
fi

# file mode survives --fix
cp "$CASES/transform_expect.c" "$OUT/mode.c"
chmod 640 "$OUT/mode.c"
if "$UNGNU" --fix "$OUT/mode.c" > "$OUT/mode.out" 2>&1 &&
	   [ "$(ls -l "$OUT/mode.c" | cut -c1-10)" = "-rw-r-----" ] &&
	   cmp -s "$CASES/transform_expect.c" "$OUT/mode.c"; then
	ok
else
	bad "--fix did not preserve the file mode"
fi

# symlinks are followed, not replaced
cp "$CASES/transform_expect.c" "$OUT/target.c"
ln -s target.c "$OUT/link.c"
if "$UNGNU" --fix "$OUT/link.c" > "$OUT/link.out" 2>&1 && [ -L "$OUT/link.c" ] &&
   cmp -s "$CASES/transform_expect.c" "$OUT/target.c"; then
	ok
else
	bad "--fix replaced the symlink or did not update its target"
fi

# invalid input must not be rewritten by --fix
cp "$CASES/invalid_unterminated_comment.c" "$OUT/broken.c"
before=$(cksum < "$OUT/broken.c")
"$UNGNU" --fix "$OUT/broken.c" > "$OUT/broken.out" 2> "$OUT/broken.err"
got=$?
if [ "$got" -eq 2 ] && [ ! -s "$OUT/broken.out" ] &&
   grep -q 'unterminated comment' "$OUT/broken.err" &&
   [ "$before" = "$(cksum < "$OUT/broken.c")" ]; then
	ok
else
	bad "invalid input: exit $got or file was modified"
fi

# large generated file
LARGE="$OUT/large.c"
{
	echo '#include <stdio.h>'
	i=0
	while [ "$i" -lt 4000 ]; do
		printf 'static int f%d(int x) { return x * %d + 1; }\n' "$i" "$((i % 7))"
		i=$((i + 1))
	done
	echo 'int use(int x) { char *s = 0; asprintf(&s, "%d", x); return __builtin_expect(x, 1) + (s != 0); }'
} > "$LARGE"
"$UNGNU" --check "$LARGE" > "$OUT/large.check" 2> "$OUT/large.err"
got=$?
if [ "$got" -eq 1 ] && [ ! -s "$OUT/large.err" ] &&
   [ "$(grep -c "^$LARGE:" "$OUT/large.check")" -eq 2 ] &&
   grep -q 'asprintf' "$OUT/large.check" && grep -q '__builtin_expect' "$OUT/large.check"; then
	ok
else
	bad "large file: unexpected --check result (exit $got)"
fi
	if "$UNGNU" --fix "$LARGE" > "$OUT/large.fixout" 2>&1 &&
	   grep -q '__builtin_expect' "$LARGE" && grep -q 'asprintf(&s' "$LARGE"; then
	ok
else
	bad "large file: --fix did not rewrite only the builtin"
fi

# database records longer than the old fixed line buffer are accepted
LONG_DB="$OUT/long.interfaces"
awk 'BEGIN { printf "long_name|function|GNU|extension|test|manual|manual|"; for (i = 0; i < 5000; i++) printf "x"; print ""; print "asprintf|function|GNU|extension|test|manual|manual|test" }' > "$LONG_DB"
if UNGNU_DB="$LONG_DB" "$UNGNU" --check "$CASES/clean.c" > "$OUT/long-db.out" 2> "$OUT/long-db.err" &&
   [ ! -s "$OUT/long-db.err" ]; then
	ok
else
	bad "long database record was not accepted"
fi

# duplicate records are rejected with an actionable location
DUP_DB="$OUT/duplicate.interfaces"
printf '%s\n' \
	'foo|function|GNU|extension|test|manual|manual|first' \
	'foo|function|GNU|extension|test|manual|manual|second' > "$DUP_DB"
UNGNU_DB="$DUP_DB" "$UNGNU" --check "$CASES/clean.c" > "$OUT/duplicate.out" 2> "$OUT/duplicate.err"
got=$?
if [ "$got" -eq 2 ] && grep -q 'duplicate interface.*foo' "$OUT/duplicate.err"; then
	ok
else
	bad "duplicate database record was not rejected"
fi

echo "$pass passed, $fail failed"
[ "$fail" -eq 0 ]
