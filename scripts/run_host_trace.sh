#!/bin/bash
cd /root/workspace/wa1-1998/game
export DISPLAY=:99 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy WA1_AUDIO_CAPTURE=/tmp/trial_audio.raw
export HLE_MSGTRACE=1
rm -f /tmp/host17_exit.log
../wa1_host17 ./WhiteAlbum-ZH.exe > ../host_trial17_debug.log 2>&1
rc=$?
date '+%F %T' > /tmp/host17_exit.log
echo "exit=$rc" >> /tmp/host17_exit.log
