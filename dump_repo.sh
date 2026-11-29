#!/bin/bash
#
# dump_repo.sh - Dump tracked repository source files for sharing
#
# Usage: ./dump_repo.sh [output_file]
#
# The tree lists ALL tracked files; ones excluded by the filters are
# marked [filtered out] and their contents are not dumped. Entries in
# FORCE_INCLUDE are always dumped, even if the filters exclude them.
#

set -euo pipefail

OUTPUT="${1:-dump_repo.txt}"
# Resolve output path before cd-ing, so relative paths behave as expected
OUTPUT="$(realpath -m "$OUTPUT")"

# Always work from the repo root so git paths and filters are consistent
cd "$(git rev-parse --show-toplevel)"

# File extensions to include
EXTENSIONS="md|cpp|h|py|sql|log"

# Directories to exclude (matched as whole path components)
EXCLUDE_DIRS=""

# Files to exclude
EXCLUDE_FILES=""

# Files to always dump, bypassing ALL filters above. Exact paths
# relative to the repo root. They don't have to be tracked by git,
# but they must exist on disk.
FORCE_INCLUDE=(
    # "src/generated/config.json"
    # "notes/scratch.txt"
)

echo "Dumping repository to: $OUTPUT"

# ---------------------------------------------------------------------------
# Collect every tracked file ONCE, plus any FORCE_INCLUDE entries that
# exist on disk but aren't tracked. The tree and the dump both derive
# from this list, so they are guaranteed to agree.
# NUL-delimited (-z) throughout to handle any filename safely.
# LC_ALL=C keeps directory entries contiguous for the tree renderer.
# ---------------------------------------------------------------------------
mapfile -d '' -t ALL_FILES < <(
    {
        git ls-files -z
        for f in "${FORCE_INCLUDE[@]}"; do
            [[ -f $f ]] && printf '%s\0' "$f"
        done
    } | LC_ALL=C sort -zu
)

# General filters as regexes. Empty exclude patterns are skipped below
# (an empty regex would match everything).
INCLUDE_RE="\.(${EXTENSIONS})$|(^|/)CMakeLists\.txt$"
EXCLUDE_DIR_RE=""
EXCLUDE_FILE_RE=""
if [[ -n $EXCLUDE_DIRS ]]; then
    EXCLUDE_DIR_RE="(^|/)(${EXCLUDE_DIRS})(/|$)"
fi
if [[ -n $EXCLUDE_FILES ]]; then
    EXCLUDE_FILE_RE="(^|/)(${EXCLUDE_FILES})$"
fi

declare -A FORCE_MAP=()
for f in "${FORCE_INCLUDE[@]}"; do
    FORCE_MAP["$f"]=1
done

passes_filters() {
    local f=$1
    [[ $f =~ $INCLUDE_RE ]] || return 1
    if [[ -n $EXCLUDE_DIR_RE && $f =~ $EXCLUDE_DIR_RE ]]; then
        return 1
    fi
    if [[ -n $EXCLUDE_FILE_RE && $f =~ $EXCLUDE_FILE_RE ]]; then
        return 1
    fi
    return 0
}

# ---------------------------------------------------------------------------
# Classify every file once: "included" / "forced" (both dumped) or
# "filtered" (listed in the tree only).
# ---------------------------------------------------------------------------
INCLUDED=()
FILTERED=()
declare -A STATUS=()
forced_count=0

for file in "${ALL_FILES[@]}"; do
    if [[ -n ${FORCE_MAP[$file]+x} ]]; then
        STATUS["$file"]="forced"
        INCLUDED+=("$file")
        forced_count=$((forced_count + 1))
    elif passes_filters "$file"; then
        STATUS["$file"]="included"
        INCLUDED+=("$file")
    else
        STATUS["$file"]="filtered"
        FILTERED+=("$file")
    fi
done

for f in "${FORCE_INCLUDE[@]}"; do
    if [[ -z ${STATUS[$f]+x} ]]; then
        echo "Warning: FORCE_INCLUDE entry not found: $f" >&2
    fi
done

# Render the full list as an indented tree (no `tree` dependency needed).
# Each record is prefixed with a one-char status field ("I"/"+"/"-")
# followed by "/", so awk sees it as field 1 and git paths start at
# field 2. (As before, filenames containing newlines would confuse the
# display; the dump itself remains NUL-safe.)
print_tree() {
    if ((${#ALL_FILES[@]} == 0)); then
        return
    fi
    local file marker
    for file in "${ALL_FILES[@]}"; do
        case "${STATUS[$file]}" in
            forced)   marker="+" ;;
            filtered) marker="-" ;;
            *)        marker="I" ;;
        esac
        printf '%s/%s\0' "$marker" "$file"
    done | tr '\0' '\n' | awk -F/ '
    {
        marker = $1
        path = ""
        for (i = 2; i < NF; i++) {
            path = (path == "" ? $i : path "/" $i)
            if (!(path in seen)) {
                seen[path] = 1
                indent = ""
                for (j = 2; j < i; j++) indent = indent "    "
                printf "%s%s/\n", indent, $i
            }
        }
        indent = ""
        for (j = 2; j < NF; j++) indent = indent "    "
        suffix = ""
        if (marker == "-") suffix = "  [filtered out]"
        else if (marker == "+") suffix = "  [force-included]"
        printf "%s%s%s\n", indent, $NF, suffix
    }'
}

{
    echo "================================================================"
    echo "Repository Dump"
    echo "Generated: $(date -u '+%Y-%m-%d %H:%M:%S UTC')"
    echo "================================================================"
    echo ""

    echo "Directory structure (all tracked files):"
    echo "----------------------------------------"
    echo "[filtered out]   = listed only, NOT dumped"
    echo "[force-included] = dumped despite the general filters"
    echo "."
    print_tree
    echo ""
    echo "================================================================"
    echo ""

    # Dump contents of included files only
    for file in "${INCLUDED[@]}"; do
        echo "================================================================"
        if [[ ${STATUS[$file]} == forced ]]; then
            echo "File: $file [force-included]"
        else
            echo "File: $file"
        fi
        echo "================================================================"
        cat "$file"
        echo ""
        echo ""
    done

} > "$OUTPUT"

# Stats (counted from the arrays, so file contents can't skew them)
line_count=$(wc -l < "$OUTPUT")
size=$(du -h "$OUTPUT" | cut -f1)

echo "Done!"
echo "  Dumped:       ${#INCLUDED[@]} ($forced_count force-included)"
echo "  Filtered out: ${#FILTERED[@]}"
echo "  Lines:        $line_count"
echo "  Size:         $size"
