#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <semaphore.h>
#include <signal.h>
#include <errno.h>

#define NUM_THREADS 10
#define LINE_LENGTH 256

int fd;
sem_t *file_semaphore;
sem_t *metrics_semaphore;
sem_t *printf_semaphore;
float total_cpu = 0;
float total_mem = 0;
unsigned long sum_rss = 0;
unsigned long sum_vsz = 0;
double avg_rss = 0.0;
double avg_vsz = 0.0;
int isRunning = 1;

void signalhandler(int signum)
{
    printf("Caught signal %d\n",signum);

    // Set the flag to stop the threads
    isRunning = 0;

    // close the file
    close(fd);

    // Close and unlink the semaphores
    sem_close(file_semaphore);
    sem_unlink("file_semaphore");
    sem_close(printf_semaphore);
    sem_unlink("printf_semaphore");
    sem_close(metrics_semaphore);
    sem_unlink("metrics_semaphore");

    exit(signum);
}

void *read_line(void *threadid) {

    int tid = *((int *)threadid);
    char line[LINE_LENGTH];
    ssize_t bytes_read;
    int line_count = 0;
    int i = 0;
    long page_size;
    int num_pages_in_memory = 0;
    int total_num_pages_used = 0;
    int pid, ppid;
    float cpu, mem;
    int rss, vsz;
    char stat[10];

    // Lock the file semaphore so that only one thread can access the file at a time
    sem_wait(file_semaphore);

    // Rewind the file pointer to the beginning
    lseek(fd, 0, SEEK_SET);

    // Skip the first line
     while (isRunning) {
        bytes_read = read(fd, &line[i], 1);
        if (bytes_read > 0) {
            if (line[i] == '\n') {
                line[i + 1] = '\0';
                line_count++;
                i = 0;
                break;
            } else {
                i++;
            }
        } else if (bytes_read == -1 && errno == EINTR) {
            // Interrupted from signal, reread
            continue;
        }
        else {
            break;      // eof
        }
    }

    // Read the rest of the lines
    while (isRunning) {
        bytes_read = read(fd, &line[i], 1);
        if (bytes_read > 0) {
            if (line[i] == '\n') {
                line[i + 1] = '\0';
                if (line_count == tid) {
                    break;
                }
                line_count++;
                i = 0;
            } else {
                i++;
            }
        }
        else if (bytes_read == -1 && errno == EINTR) {
            // Interrupted from signal, reread
            continue;
        }
        else {
            break; // eof
        }
    }

    // if it couldn't read the file
    if (bytes_read == -1) {
        perror("Error reading file");
    }

    // Unlock the semaphore
    sem_post(file_semaphore);


    // If program is not running anymore
    if (!isRunning) {
        pthread_exit(NULL);
    }


    sscanf(line, "%d %f %f %d %d %s %d", &pid, &cpu, &mem, &rss, &vsz, stat, &ppid);

    // Lock the printf semaphore so that only one thread can print
    sem_wait(printf_semaphore);
    printf("Stats for pid: %d, CPU: %.1f, MEM: %.1f, RSS: %d, VSZ:%d, STAT: %s, PPID: %d\n", pid, cpu, mem, rss, vsz, stat, ppid);
    sem_post(printf_semaphore);


    // Get the page size
    page_size = sysconf(_SC_PAGESIZE);


    // Number of pages right now in memory
    num_pages_in_memory = rss / (page_size/1024);

    // Total number of pages used so far
    total_num_pages_used = vsz / (page_size/1024);



    // Lock the metrics semaphore so that only one thread can print
    sem_wait(printf_semaphore);
    printf("Stats for pid: %d, page size: %ld, pages: %d, total pages: %d\n", pid, page_size, num_pages_in_memory, total_num_pages_used);
    sem_post(printf_semaphore);

    // Calculation of the metrics
    sem_wait(metrics_semaphore);
    total_cpu += cpu;
    total_mem += mem;

    sum_rss += rss;
    sum_vsz += vsz;
    sem_post(metrics_semaphore);

    pthread_exit(NULL);
}

int main() {
    int i;
    int id;
    pthread_t threads[NUM_THREADS];
    int thread_ids[NUM_THREADS];
    
    // Register signal and signal handler
    signal(SIGINT, signalhandler);

    printf("Retrieving top 10 processes\n");
    printf("Spawning one thread per process\n");
    printf("Current top 10 resource metrics:\n");

    // Create & Initialize semaphores to 1
    file_semaphore = sem_open("file_semaphore", O_CREAT, 0644, 1);
    if (file_semaphore == SEM_FAILED) {
        perror("Error creating semaphore");
        return 1;
    }

    printf_semaphore = sem_open("printf_semaphore", O_CREAT, 0644, 1);
    if (printf_semaphore == SEM_FAILED) {
        perror("Error creating semaphore");
        return 1;
    }

    metrics_semaphore = sem_open("metrics_semaphore", O_CREAT, 0644, 1);
    if (metrics_semaphore == SEM_FAILED) {
        perror("Error creating semaphore");
        return 1;
    }

    // Open the file. All threads have a common file descriptor
    fd = open("processes.txt", O_RDONLY);
    if (fd == -1) {
        perror("Error opening file");
        return 1;
    }


    // Create threads
    for (i = 0; i < NUM_THREADS; i++) {
        thread_ids[i] = i;
        pthread_create(&threads[i], NULL, read_line, (void *)&thread_ids[i]);
    }

    for (i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    // Close & unlink semaphores
    sem_close(file_semaphore);
    sem_unlink("file_semaphore");
    sem_close(printf_semaphore);
    sem_unlink("printf_semaphore");
    sem_close(metrics_semaphore);
    sem_unlink("metrics_semaphore");
    
    // Calculation of the average RSS and VSZ
    avg_rss = (double)sum_rss / NUM_THREADS;
    avg_vsz = (double)sum_vsz / NUM_THREADS;

    printf("SUM CPU%%: %.1f%%\n", total_cpu);
    printf("SUM MEM%%: %.1f%%\n", total_mem);
    printf("RSS AVERAGE: %.1f\n", avg_rss);
    printf("VSZ AVERAGE: %.1f\n", avg_vsz);


    return 0;
}
