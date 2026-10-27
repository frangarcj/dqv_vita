#!/bin/bash
# build + run + show log tail:  tools/br.sh [duration] [shots]
export VITASDK=/usr/local/vitasdk PATH=/usr/local/vitasdk/bin:$PATH
cd "$(dirname "$0")/../build" && make -j10 2>&1 | grep -E "error|undefined reference|warning: .*(implicit|incompatible)" ; cd ..
tools/run_vita3k.sh ${1:-60} ${2:-20,40} 2>&1 | tail -4
