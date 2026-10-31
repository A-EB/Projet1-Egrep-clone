#!/bin/sh
set -eu

project_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
data_dir=${DATA_DIR:-"$project_dir/Data"}
temporary_file=

if ! command -v curl >/dev/null 2>&1; then
    printf 'Error: curl is required to download the Gutenberg corpus.\n' >&2
    exit 1
fi

trap 'if [ -n "$temporary_file" ]; then rm -f "$temporary_file"; fi' 0 HUP INT TERM

while IFS='|' read -r category filename book_id; do
    [ -n "$category" ] || continue
    destination="$data_dir/$category/$filename"
    if [ -s "$destination" ]; then
        printf 'Already present: %s\n' "$destination"
        continue
    fi

    mkdir -p "$(dirname -- "$destination")"
    temporary_file="$destination.part.$$"
    url="https://www.gutenberg.org/cache/epub/$book_id/pg$book_id.txt"
    printf 'Downloading: %s\n' "$destination"
    curl --fail --location --silent --show-error --retry 3 "$url" --output "$temporary_file"
    mv "$temporary_file" "$destination"
    temporary_file=
done <<'BOOKS'
Big|bible.txt|10
Big|monte_cristo.txt|1184
Big|shakespeare.txt|100
Big|The Complete Works of William Shakespeare.txt|100
Big|war_and_peace.txt|2600
Mid|moby_dick.txt|2701
Mid|mousquetaires.txt|13951
Small|alice.txt|11
Small|frankenstein.txt|84
Small|les_miserables.txt|135
Small|pride.txt|1342
BOOKS