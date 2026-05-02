#include <stdio.h>
#include <pthread.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <stdint.h> 


volatile long long counter = 0;         
pthread_mutex_t counter_mutex;           


#define GPIO_PIN_2 392                    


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

int gpio_export(unsigned int gpio) {
    int fd, len;
    char buf[64];
    fd = open("/sys/class/gpio/export", O_WRONLY);
    if (fd < 0) { perror("gpio/export"); return fd; }
    len = snprintf(buf, sizeof(buf), "%d", gpio);
    write(fd, buf, len);
    close(fd);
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
    return 0;
}


void led_on(int led_num) {
    
    if (led_num == 2) {
        gpio_set_value(GPIO_PIN_2, 1);
    }
}

void led_off(int led_num) {
    
    if (led_num == 2) {
        gpio_set_value(GPIO_PIN_2, 0);
    }
}


void* worker_thread(void* arg) {
    int thread_id = *(int*)arg;
    printf("[T%d] Thread %d started\n", thread_id, thread_id);
    
    for (int i = 0; i < 10000; i++) {
        
        
        pthread_mutex_lock(&counter_mutex);
        
        
        led_on(2);
        
        if (i == 0) {
            printf("[T%d] Entering Critical Section\n", thread_id);
        }
        
       
        usleep(100); 
        
      
        counter++;
        
      
        if (i == 0) {
            printf("[T%d] Leaving Critical Section\n", thread_id);
        }

      
        led_off(2);
        
       
        pthread_mutex_unlock(&counter_mutex);
    }
    
    pthread_exit(NULL);
}

int main() {
    pthread_t t1, t2;
    int id1 = 1, id2 = 2;
    void* status;
    

    gpio_export(GPIO_PIN_2);
    
 
    gpio_set_dir(GPIO_PIN_2, "out");
    
    
    pthread_mutex_init(&counter_mutex, NULL);
    
    printf("[Main] Creating 2 worker threads...\n");
    
    pthread_create(&t1, NULL, worker_thread, (void*)&id1);
    pthread_create(&t2, NULL, worker_thread, (void*)&id2);
    
    pthread_join(t1, &status);
    pthread_join(t2, &status);
    
   
    printf("Final counter value: %lld\n", counter);
    
    
    pthread_mutex_destroy(&counter_mutex);
    
   
    gpio_unexport(GPIO_PIN_2);
    return 0;
}
