#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <stdint.h>
#include <fcntl.h>
#include <string.h>


volatile long long shared_value = 0;
volatile long long t1_value = 0;
volatile long long t2_value = 0;
pthread_mutex_t value_mutex;
sem_t heartbeat_sem;
volatile int computation_done = 0;

#define GPIO_PIN 396

int gpio_export(unsigned int gpio) {
    int fd, len;
    char buf[64];
    fd = open("/sys/class/gpio/export", O_WRONLY);
    if (fd < 0) { perror("gpio/export"); return fd; }
    len = snprintf(buf, sizeof(buf), "%d", gpio);
    write(fd, buf, len);
    close(fd);
    printf("[GPIO] GPIO %d exported successfully\n", gpio);
    return 0;
}


int gpio_unexport(unsigned int gpio) {
    int fd, len;
    char buf[64];
    fd = open("/sys/class/gpio/unexport", O_WRONLY);
    if (fd < 0) { perror("gpio/unexport"); return fd; }
    len = snprintf(buf, sizeof(buf), "%d", gpio);
    write(fd, buf, len);
    close(fd);
    printf("[GPIO] GPIO %d unexported successfully\n", gpio);
    return 0;
}


int gpio_set_dir(unsigned int gpio, const char* dir) {
    int fd;
    char buf[64];
    snprintf(buf, sizeof(buf), "/sys/class/gpio/gpio%d/direction", gpio);
    
    fd = open(buf, O_WRONLY);
    if (fd < 0) {
        perror("gpio/direction");
        return fd;
    }
    
    write(fd, dir, strlen(dir));
    close(fd);
    printf("[GPIO] GPIO %d direction set to %s\n", gpio, dir);
    return 0;
}

int gpio_set_value(unsigned int gpio, int value) {
    int fd;
    char buf[64];
    snprintf(buf, sizeof(buf), "/sys/class/gpio/gpio%d/value", gpio);
    
    fd = open(buf, O_WRONLY);
    if (fd < 0) {
        perror("gpio/value");
        return fd;
    }
    
  
    if (value)
        write(fd, "1", 1);
    else
        write(fd, "0", 1);
        
    close(fd);
    return 0;
}


void led_on(int led_num) {
    printf("[GPIO] LED %d ON\n", led_num);
    
    gpio_set_value(GPIO_PIN, 1); 
}

void led_off(int led_num) {
    printf("[GPIO] LED %d OFF\n", led_num);
    
    gpio_set_value(GPIO_PIN, 0); 
}


void* worker_thread_1(void* arg) {
    printf("[T1] Worker Thread 1 started - Data Parallelism\n");
    printf("[T1] Adding 25,000,000...\n");
    
    for (long long i = 1; i <= 25000000; i++) {
        t1_value += i;
       
        if (i % 1000000 == 0)
            usleep(100000);   
    }
    printf("[T1] Phase 2 completed\n");
    printf("[T1] T1 Local Result: %lld\n", t1_value);
    pthread_exit(NULL);
}


void* worker_thread_2(void* arg) {
    printf("[T2] Worker Thread 2 started - Data Parallelism\n");
    printf("[T2] Adding 25,000,000...\n");
    for (long long i = 25000001; i <= 50000000; i++) {
        t2_value += i;
        if (i % 1000000 == 0) 
            usleep(100000);
    }
    printf("[T2] T2 Local Result: %lld\n", t2_value);
    pthread_exit(NULL);
}

void* monitor_thread(void* arg) {
    printf("[T3] Monitor Thread started\n");
    long long blink_count = 0;
    
    while (!computation_done) {
        led_on(1);  
        printf("[T3] LED 1 ON (Heartbeat #%lld)\n", ++blink_count);
        usleep(500000); // 亮 0.5 秒
        
        led_off(1); 
        printf("[T3] LED 1 OFF\n");
        usleep(500000); // 暗 0.5 秒
    }

    // 計算完成，恆亮
    led_on(1); 
    printf("[T3] Setting LED 1 to Steady ON (Computation Done)\n");
    printf("[T3] Computation completed! LED control finished\n");
    pthread_exit(NULL);
}

int main() {
    pthread_t t1, t2, t3;
    void* status;
    
    printf("=== LAB 9 - Project 1 ===\n");
  
    printf("Expected result: 1,250,000,025,000,000\n\n");
    
    pthread_mutex_init(&value_mutex, NULL);
    sem_init(&heartbeat_sem, 0, 1);
    
    
    gpio_export(GPIO_PIN);
    
  
    gpio_set_dir(GPIO_PIN, "out");
    
    
    printf("[Main] Creating threads...\n");
    pthread_create(&t1, NULL, worker_thread_1, NULL);
    pthread_create(&t2, NULL, worker_thread_2, NULL);
    pthread_create(&t3, NULL, monitor_thread, NULL);
    
    printf("[Main] Waiting for workers...\n");
    pthread_join(t1, &status);
    pthread_join(t2, &status);
    
    computation_done = 1;
    pthread_join(t3, &status);
    
    pthread_mutex_lock(&value_mutex);
    shared_value = t1_value + t2_value;
    pthread_mutex_unlock(&value_mutex);
    
    printf("\n=== Final Result ===\n");
    printf("Total (Aggregated): %lld\n", shared_value);

    pthread_mutex_destroy(&value_mutex);
    sem_destroy(&heartbeat_sem);
    
    printf("[Main] Unexporting GPIO %d...\n", GPIO_PIN);
    gpio_unexport(GPIO_PIN);
    
    return 0;
}
