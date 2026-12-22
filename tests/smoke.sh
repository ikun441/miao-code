#!/bin/sh
set -eu
bin=./miao
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"$bin" --version >"$tmp/version"
grep -q '0.3.0' "$tmp/version"
"$bin" check examples/hello.miao
"$bin" run examples/hello.miao >"$tmp/hello"
grep -q '猫猫批准了这个答案' "$tmp/hello"
"$bin" check examples/cats.miao
"$bin" run examples/cats.miao >"$tmp/cats"
grep -q '老六已经埋伏好了' "$tmp/cats"
grep -q '战绩' "$tmp/cats"
"$bin" check examples/advanced.miao
"$bin" run examples/advanced.miao >"$tmp/advanced"
grep -q '奉先 喵，喵嗷！' "$tmp/advanced"
grep -q '接住异常' "$tmp/advanced"
grep -q '^42$' "$tmp/advanced"
cat >"$tmp/bad.miao" <<'MIAO'
回窝;
MIAO
if "$bin" check "$tmp/bad.miao" >"$tmp/out" 2>"$tmp/err"; then exit 1; fi
grep -q '哦内个内个 错误：' "$tmp/err"
echo 'miao-code smoke tests passed'
