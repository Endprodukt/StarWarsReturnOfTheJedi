#!/bin/sh
# deploy.sh - copy the Pi build (sh tools/build_pi.sh) to the cabinet, put it in
# place and start it there (as Star Wars Enhanced's tools/deploy.sh). A running
# copy is ended first; leaving the game brings the cabinet's menu back
# (package/run.sh). Run from the project's folder in Git Bash. Arguments go to the game.
K="-i $HOME/.ssh/id_ed25519_vectorpie -o ConnectTimeout=8 -o BatchMode=yes"
H=pi@192.168.0.122
D=/persistent/games/rtj
ssh $K $H "mkdir -p $D/save" || exit 1
scp -q $K build-pi/rtj $H:$D/rtj.new || exit 1
scp -q $K package/game.ini package/run.sh package/marquee.png $H:$D/ || exit 1
ssh $K $H "rm -rf $D/sounds" && scp -q -r $K package/sounds $H:$D/sounds || exit 1
# NOSTART=1: the files only, the game is not started and a running one left alone
# (owner 2026-12-09: "aufspielen aber NICHT starten"); the next start takes the new one
if [ -n "$NOSTART" ]; then
    ssh $K $H "cd $D && chmod 755 rtj.new run.sh && mv -f rtj.new rtj && md5sum rtj && grep '^version' game.ini; pgrep -x rtj > /dev/null && echo OLD-GAME-STILL-RUNNING || echo not-started"
    md5sum build-pi/rtj
    exit 0
fi
# the old run.sh first (left alive it brings the menu back while the new game
# starts), then the old game, then the new one (see Star Wars Enhanced's deploy.sh)
ssh $K $H "cd $D && pkill -f 'sh \./run\.sh'; pkill -INT -x rtj; for i in 1 2 3 4 5 6; do pgrep -x rtj > /dev/null || break; sleep 0.5; done; pkill -KILL -x rtj; while pgrep -x rtj > /dev/null; do sleep 0.3; done; sleep 2; chmod 755 rtj.new run.sh && mv -f rtj.new rtj && md5sum rtj && grep '^version' game.ini && (setsid nohup ./run.sh $* > /dev/null 2>&1 &) ; for i in \$(seq 1 40); do sleep 0.5; pgrep -x rtj > /dev/null && break; done; sleep 3; pgrep -x rtj > /dev/null && echo game-running || echo GAME-NOT-RUNNING; pgrep -x vector_pie_menu > /dev/null && echo MENU-STILL-RUNNING; tail -n 5 run.log"
md5sum build-pi/rtj
