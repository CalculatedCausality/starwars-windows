#!/bin/bash
cd /mnt/c/PhantomMenace/test; rm -f m*.png
nice /mnt/c/PhantomMenace/build-tools/tc/python/python.exe 'C:\PhantomMenace\test\play.py' "$@" 2>&1; tail -n +28 run.log | tail -c 1500
mapfile -t F < <(ls m*.png); for f in "${F[@]}"; do echo "file '$PWD/$f'"; done > list.txt
ffmpeg -v error -y -f concat -safe 0 -i list.txt -vf "scale=320:240,tile=5x4" -frames:v 1 /tmp/opencode/show/phantom/play.png
