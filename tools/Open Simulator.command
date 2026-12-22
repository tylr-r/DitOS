#!/bin/zsh
set -eu
cd "${0:A:h:h}"
url=http://127.0.0.1:18765
if curl --noproxy '*' --silent --fail --max-time 2 "$url/state" | grep -q '"radio":'; then
    open "$url/"
else
    echo 'Starting the UV-5R Mini simulator. Keep this window open while you use it.'
    exec make -s -f rust/Makefile demo SIM_ARGS="--port 18765"
fi
