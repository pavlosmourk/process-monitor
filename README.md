# Process Monitor

A small Linux tool that monitors the 10 most CPU-intensive processes, written in C and Bash.
Built for the *Operating Systems* course, Department of Informatics and Telematics, Harokopio University (2025).

## How it works
- **`run.sh`** runs every 30 seconds: it finds the top 10 processes with `ps`, detects **zombie processes** and kills their parent, writes the process list to `processes.txt` and launches the C program.
- **`monitor.c`** spawns **one POSIX thread per process**. Each thread reads its own line from the shared file and prints the process stats (CPU, memory, RSS, VSZ, pages in memory).
- Access to the shared file, the console output and the shared totals is synchronised with **named semaphores**.
- At the end the program prints the total CPU % and memory % and the average RSS/VSZ.
- **Signal handling**: `Ctrl+C` stops the threads cleanly, closes the file and removes the semaphores.

## Tech
C · POSIX threads · semaphores · signals · Bash · Linux

## Run (Linux)
```bash
chmod +x run.sh
./run.sh
```
