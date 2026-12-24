#!/bin/sh
# Stop the VectorPie menu, run the game on the board, bring the menu back
# (same as Star Wars Enhanced's run.sh). Arguments go to the game.
sudo -n systemctl stop getty@tty1
while pgrep -x vector_pie_menu > /dev/null; do sleep 1; done
sleep 1
cd "$(dirname "$0")" || exit 1
chmod +x rtj
VP_OUTPUT=dvg VP_STATS=1 ./rtj "$@" > run.log 2>&1
sudo -n systemctl start getty@tty1
