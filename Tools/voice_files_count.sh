#!/bin/bash
# Writes how many voice files are on disk to F:/ADP-Logs/voice-files-on-disk.txt (owner 12-01: every time the voice
# run stops, for any reason). Appends one line to F:/ADP-Logs/voice-files-history.txt too, so counts can be compared.
# Usage: bash Tools/voice_files_count.sh [why]
D=/f/ADP-VoicePremade; O=/f/ADP-Logs/voice-files-on-disk.txt; why=${1:-stopped}
n=$(find $D -name '*.ogg' | wc -l)
mb=$(du -sm $D | cut -f1)
{
echo "Voice files on disk, $(date '+%Y-%m-%d %H:%M') ($why)"
echo "Total: $n files, $mb MB"
echo "Last progress per part:"
grep -a "part [0-9]/[0-9] [0-9]" /f/ADP-Logs/pregen.txt | tail -3 | sed 's/, ~.*//'
echo "Voices with files: $(find $D -mindepth 1 -maxdepth 1 -type d | wc -l)"
echo "Half-written files left: $(find $D -name '*.tmp' | wc -l)"
} > $O
echo "$(date '+%Y-%m-%d %H:%M') $why: $n files, $mb MB" >> /f/ADP-Logs/voice-files-history.txt
cat $O
