#!/bin/bash
set -u
cd /root/workspace/wa1-1998
pkill -x wa1_host17 2>/dev/null || true
pkill -x Xvfb 2>/dev/null || true
rm -f /tmp/title17.ready
rm -rf snaps17; mkdir -p snaps17
rm -f /tmp/trial_audio.raw
Xvfb :99 -screen 0 1280x960x24 -nolisten tcp > /tmp/xvfb16.log 2>&1 &
sleep 1
cd game
SDL_AUDIODRIVER=dummy WA1_AUDIO_CAPTURE=/tmp/trial_audio.raw DISPLAY=:99 SDL_VIDEODRIVER=x11 ../wa1_host17 ./WhiteAlbum-ZH.exe > ../host_trial17.log 2>&1 &
sleep 5
export DISPLAY=:99
HP=$(pgrep -x wa1_host17 | head -1)
echo "hostpid=$HP"
[ -n "$HP" ] && echo "$HP" > /tmp/trial17.pid
found=0
for i in $(seq 1 300); do
    HP=$(pgrep -x wa1_host17 | head -1)
    if [ -z "$HP" ]; then echo GAME_DIED; break; fi
    kill -USR1 "$HP" 2>/dev/null
    sleep 0.15
    cp /root/workspace/wa1-1998/snap.ppm /root/workspace/wa1-1998/snaps17/latest.ppm 2>/dev/null
    if [ "$(python3 /root/workspace/wa1-1998/is_title.py /root/workspace/wa1-1998/snap.ppm 2>/dev/null)" = "1" ]; then
        echo TITLE_READY
        date > /tmp/title17.ready
        found=1
        break
    fi
    sleep 1.7
done
[ "$found" = 1 ] || echo TITLE_NOT_FOUND
while true; do
    HP=$(pgrep -x wa1_host17 | head -1)
    kill -USR1 "$HP" 2>/dev/null
    sleep 0.15
    cp /root/workspace/wa1-1998/snap.ppm /root/workspace/wa1-1998/snaps17/latest.ppm 2>/dev/null
    sleep 1.8
done
