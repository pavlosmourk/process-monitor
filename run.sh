#!/bin/bash

# Function to handle SIGINT
handle_sigint() {
    kill -SIGINT "$run_pid"
    wait "$run_pid"
    exit 0
}

# Compile the run program
gcc -pthread -o run monitor.c

# Set up to catch SIGINT
trap handle_sigint SIGINT

while true; do

    # Check for zombie processes
    ps_output=$(ps -eo pid,pcpu,pmem,rss,vsize,stat,ppid --sort -%cpu | head -11)

    # Get the PPIDs of the zombie processes and insert them into an array
    zombie_ppids=($(echo "$ps_output" | grep -w Z | awk '{print $7}'))

    # For each PPID in the array, kill the parent process
    for ppid in "${zombie_ppids[@]}"; do
        echo "ZOMBIE PROCESS ALARM: parent process to kill: $ppid"
        kill -9 "$ppid"
    done

    # Execute the ps command again and store the results to processes.txt
    # This time without the zombie processes
    ps -eo pid,pcpu,pmem,rss,vsize,stat,ppid --sort -%cpu | head -11 > processes.txt

    # Start the "run" program
    ./run &
    run_pid=$!

    # Wait to finish
    wait "$run_pid"

    # Wait for 30 seconds before repeating
    sleep 30
done
