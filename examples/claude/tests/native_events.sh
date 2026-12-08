#!/bin/sh
# Runs native_events.cpp in a virtual X display and types "scinc." into its
# window with xdotool; needs xvfb-run and xdotool. Extra arguments go to
# Scinc before the file name, for example:
#   ./native_events.sh            # the VM
#   ./native_events.sh -native    # compiled C
# Prints the program's output: typed 'scinc', 5 characters, ...
cd "$(dirname "$0")"
SCINC=${SCINC:-Scinc}
xvfb-run -a sh -c '
	"$0" "$@" native_events.cpp > native_events.out 2>/dev/null &
	pid=$!
	# the display has only its root window until the program makes its own
	# (Scinc windows carry no process id, so search by visibility)
	n=0
	while [ "$(xdotool search --onlyvisible --name "" 2>/dev/null | wc -l)" -lt 2 ] && [ $n -lt 100 ]; do
		sleep 0.1; n=$((n+1))
	done
	win=$(xdotool search --onlyvisible --name "" 2>/dev/null | tail -1)
	sleep 0.5
	xdotool windowfocus "$win" 2>/dev/null
	xdotool type --delay 100 "scinc."
	wait $pid
' "$SCINC" "$@"
cat native_events.out
rm -f native_events.out
