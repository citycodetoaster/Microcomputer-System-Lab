#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <iostream>

using namespace std;

// 匯出 GPIO
int gpio_export(unsigned int gpio) {
    int fd, len;
    char buf[64];

    fd = open("/sys/class/gpio/export", O_WRONLY);
    if (fd < 0) {
        perror("gpio/export");
        return fd;
    }

    len = snprintf(buf, sizeof(buf), "%d", gpio);
    write(fd, buf, len);
    close(fd);
    return 0;
}

// 取消匯出 GPIO
int gpio_unexport(unsigned int gpio) {
    int fd, len;
    char buf[64];

    fd = open("/sys/class/gpio/unexport", O_WRONLY);
    if (fd < 0) {
        perror("gpio/unexport");
        return fd;
    }

    len = snprintf(buf, sizeof(buf), "%d", gpio);
    write(fd, buf, len);
    close(fd);
    return 0;
}

// 設定方向
int gpio_set_dir(unsigned int gpio, string dirStatus) {
    int fd;
    char buf[64];

    snprintf(buf, sizeof(buf), "/sys/class/gpio/gpio%d/direction", gpio);

    fd = open(buf, O_WRONLY);
    if (fd < 0) {
        perror("gpio/direction");
        return fd;
    }

    if (dirStatus == "out") {
        write(fd, "out", 4);
    } else {
        write(fd, "in", 3);
    }
    close(fd);
    return 0;
}

// 設定數值
int gpio_set_value(unsigned int gpio, int value) {
    int fd;
    char buf[64];

    snprintf(buf, sizeof(buf), "/sys/class/gpio/gpio%d/value", gpio);

    fd = open(buf, O_WRONLY);
    if (fd < 0) {
        perror("gpio/set-value");
        return fd;
    }

    if (value == 0) {
        write(fd, "0", 2);
    } else {
        write(fd, "1", 2);
    }
    close(fd);
    return 0;
}

// 主程式
int main(int argc, char *argv[]) {
    if (argc != 3) {
        cout << "Usage: " << argv[0] << " <LED1|LED2|LED3|LED4> <on|off>" << endl;
        return 1;
    }

    string led = argv[1];
    string state = argv[2];

    // 根據實際硬體設定 GPIO number
    int gpio_number = -1;
    if (led == "LED1") gpio_number = 429;
    else if (led == "LED2") gpio_number = 255;
    else if (led == "LED3") gpio_number = 392;
    else if (led == "LED4") gpio_number = 396;
    else if (led == "Mode_Shine"){
	    for (int i=0;i<std::stoi(state) * 2;i++){
		if(i%2==0){
			gpio_set_value(429, 1);
			gpio_set_value(255, 1);
			gpio_set_value(392, 0);
			gpio_set_value(396, 0);
			sleep(1);
		}else{
			gpio_set_value(429, 0);
			gpio_set_value(255, 0);
			gpio_set_value(392, 1);
			gpio_set_value(396, 1);
			sleep(1);
		}
	}
	gpio_set_value(429, 0);
	gpio_set_value(255, 0);
	gpio_set_value(392, 0);
	gpio_set_value(396, 0);
}
    else{
        return 1;
    }

    // 匯出 + 設定輸出
    gpio_export(gpio_number);
    gpio_set_dir(gpio_number, "out");

    // 控制 on/off
    if (state == "on") {
        gpio_set_value(gpio_number, 1);
    } else if (state == "off") {
        gpio_set_value(gpio_number, 0);
    } else {
        return 1;
    }
    return 0;
}

