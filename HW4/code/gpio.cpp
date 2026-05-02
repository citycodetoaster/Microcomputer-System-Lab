#include <iostream>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>
#include <cstring>
#include <sys/stat.h>
// === GPIO 腳位設定 ===
struct GpioPin {
    int id;
    bool exported;
};

std::vector<GpioPin> gpios = {
    {429, false}, // LED1
    {255, false}, // LED2
    {392, false}, // LED3
    {396, false}  // LED4
};

// === 寫檔工具 ===
int write_file(const std::string &path, const std::string &value) {
    std::ofstream file(path);
    if (!file.is_open()) {
        perror(("open " + path).c_str());
        return -1;
    }
    file << value;
    file.close();
    return 0;
}

// === 匯出 GPIO ===
bool gpio_exists(int id) {
    std::string path = "/sys/class/gpio/gpio" + std::to_string(id);
    struct stat st;
    return (stat(path.c_str(), &st) == 0);
}



// === 設定方向 ===
int set_direction(const GpioPin &g, const std::string &dir) {
    std::string path = "/sys/class/gpio/gpio" + std::to_string(g.id) + "/direction";
    return write_file(path, dir);
}
int export_gpio(GpioPin &g) {
    if (g.exported || gpio_exists(g.id)) {
        g.exported = true;
        return 0;
    }
    write_file("/sys/class/gpio/export", std::to_string(g.id));
    usleep(100000);
    g.exported = true;
    set_direction(g, "out");
    return 0;
}
// === 設定值 ===
int set_value(const GpioPin &g, int v) {
    std::string path = "/sys/class/gpio/gpio" + std::to_string(g.id) + "/value";
    return write_file(path, v ? "1" : "0");
}

// === 初始化所有腳位 ===
void ensure_export_all() {
    for (auto &g : gpios) {
        export_gpio(g);

    }
}
static bool firstInit = true;
// === 主程式 ===
int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::cerr << "Usage:\n"
                  << "  sudo ./gpio <LED#> <on|off>\n"
                  << "  sudo ./gpio blink <times>\n";
        return 1;
    }


        ensure_export_all();


    std::string cmd = argv[1];

    // 單燈控制
    if (cmd == "1" || cmd == "2" || cmd == "3" || cmd == "4") {
        if (argc < 3) {
            std::cerr << "Error: missing 'on' or 'off'.\n";
            return 1;
        }
        int idx = std::stoi(cmd) - 1;
        std::string mode = argv[2];

        if (mode == "on") {
            set_value(gpios[idx], 1);
            std::cout << "LED" << (idx + 1) << " ON\n";
        } else if (mode == "off") {
            set_value(gpios[idx], 0);
            std::cout << "LED" << (idx + 1) << " OFF\n";
        } else {
            std::cerr << "Invalid mode: " << mode << "\n";
            return 1;
        }
    }

    // 閃爍模式
    else if (cmd == "blink") {
        if (argc < 3) {
            std::cerr << "Error: missing blink times.\n";
            return 1;
        }

        int times = std::stoi(argv[2]);
        std::cout << "Blinking " << times << " times...\n";

        for (int t = 0; t < times *2 ; ++t) {
            // 偶數組亮、奇數組暗
            bool phase = (t % 2 == 0);
            set_value(gpios[0], phase);
            set_value(gpios[1], phase);
            set_value(gpios[2], !phase);
            set_value(gpios[3], !phase);
            usleep(300000); // 0.3 秒
        }

        // 結束後全部關閉
        for (auto &g : gpios) {
            set_value(g, 0);
        }
        std::cout << "Blink done.\n";
    }

    else {
        std::cerr << "Invalid command: " << cmd << "\n";
        return 1;
    }

    return 0;
}
