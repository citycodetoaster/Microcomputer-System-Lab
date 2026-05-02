#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QPixmap>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <sys/types.h>
#include <sys/stat.h>
#include <cstdio>

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    gpios[0] = {429, false}; // LED1
    gpios[1] = {255, false}; // LED2
    gpios[2] = {392, false}; // LED3
    gpios[3] = {396, false}; // LED4

    ensure_export_all();

    // 預設顯示（使用 resource）
    QPixmap pix("/home/nvidia/Desktop/lab03/lab03/drawn-light-bulb.png");
    if (!pix.isNull()) {
        ui->label_1->setPixmap(pix.scaled(ui->label_1->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    if (!pix.isNull()) {
        ui->label_2->setPixmap(pix.scaled(ui->label_2->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    if (!pix.isNull()) {
        ui->label_3->setPixmap(pix.scaled(ui->label_3->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
    if (!pix.isNull()) {
        ui->label_4->setPixmap(pix.scaled(ui->label_4->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    blinkTimer = new QTimer(this);
    connect(blinkTimer, &QTimer::timeout, this, &MainWindow::handleBlinkTimeout);

    auto *shortcutIncrease = new QShortcut(QKeySequence("7"), this);
    auto *shortcutDecrease = new QShortcut(QKeySequence("8"), this);

    connect(shortcutIncrease, &QShortcut::activated, this, [=](){
        ui->spinBox->stepUp();
    });

    connect(shortcutDecrease, &QShortcut::activated, this, [=](){
         ui->spinBox->stepDown();
    });

}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::on_ShineButton_clicked()
{
    QString path;
    QPixmap pix;

    // label 1
    path = ui->checkBox->isChecked()
           ? "/home/nvidia/lab03/lab03/light-bulb.png"
           : "/home/nvidia/lab03/lab03/drawn-light-bulb.png";
    pix.load(path);
    if (!pix.isNull()) ui->label_1->setPixmap(pix.scaled(ui->label_1->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    else ui->label_1->clear();

    // label 2
    path = ui->checkBox_2->isChecked()
           ? "/home/nvidia/lab03/lab03/light-bulb.png"
           : "/home/nvidia/lab03/lab03/drawn-light-bulb.png";
    pix.load(path);
    if (!pix.isNull()) ui->label_2->setPixmap(pix.scaled(ui->label_2->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    else ui->label_2->clear();

    // label 3
    path = ui->checkBox_3->isChecked()
           ? "/home/nvidia/lab03/lab03/light-bulb.png"
           : "/home/nvidia/lab03/lab03/drawn-light-bulb.png";
    pix.load(path);
    if (!pix.isNull()) ui->label_3->setPixmap(pix.scaled(ui->label_3->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    else ui->label_3->clear();

    // label 4
    path = ui->checkBox_4->isChecked()
           ? "/home/nvidia/lab03/lab03/light-bulb.png"
           : "/home/nvidia/lab03/lab03/drawn-light-bulb.png";
    pix.load(path);
    if (!pix.isNull()) ui->label_4->setPixmap(pix.scaled(ui->label_4->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    else ui->label_4->clear();

    set_value(gpios[0], ui->checkBox->isChecked());
    set_value(gpios[1], ui->checkBox_2->isChecked());
    set_value(gpios[2], ui->checkBox_3->isChecked());
    set_value(gpios[3], ui->checkBox_4->isChecked());

}
void MainWindow::on_SwitchButton_clicked()
{
    bool ok;
    int N = ui->textEdit->toPlainText().toInt(&ok);

    if (!ok || N <= 0) return;

    blinkTotalCount = N * 2; // 每次閃爍包含兩組交替
    blinkCurrentStep = 0;

    blinkTimer->start(20*(100-ui->horizontalSlider->value())); // 每 10*(100-value)ms 閃一次，可自行調整速度
}

void MainWindow::handleBlinkTimeout()
{
    if (blinkCurrentStep >= blinkTotalCount && !switchOn) {
        // 全部結束，全部熄滅
        updateLEDGroup(0, false);
        updateLEDGroup(1, false);
        blinkTimer->stop();
        return;
    }

    // 輪流閃爍：偶數 step -> 第一組，奇數 step -> 第二組
    if (blinkCurrentStep % 2 == 0) {
        updateLEDGroup(0, true);  // 第一組亮
        updateLEDGroup(1, false); // 第二組暗
    } else {
        updateLEDGroup(0, false);
        updateLEDGroup(1, true);
    }

    if(switchOn == false) blinkCurrentStep++;
    else blinkCurrentStep = !blinkCurrentStep;
}

void MainWindow::updateLEDGroup(int group, bool on)
{
    if (group == 0) {
        ui->checkBox->setChecked(on);
        setLabelPixmap(ui->label_1, on);
        ui->checkBox_2->setChecked(on);
        setLabelPixmap(ui->label_2, on);
        set_value(gpios[0], on ? 1 : 0);
        set_value(gpios[1], on ? 1 : 0);
    } else if (group == 1) {
        ui->checkBox_3->setChecked(on);
        setLabelPixmap(ui->label_3, on);
        ui->checkBox_4->setChecked(on);
        setLabelPixmap(ui->label_4, on);
        set_value(gpios[2], on ? 1 : 0);
        set_value(gpios[3], on ? 1 : 0);
    }
}


// 工具：設定 label 圖片（on = 點亮）
void MainWindow::setLabelPixmap(QLabel* lbl, bool on)
{
    QString path = on ? "/home/nvidia/lab03/lab03/light-bulb.png"
                      : "/home/nvidia/lab03/lab03/drawn-light-bulb.png";
    QPixmap pix(path);
    if (!pix.isNull()) {
        lbl->setPixmap(pix.scaled(lbl->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
}

int MainWindow::write_file(const char* path, const char* value) {
    int fd = open(path, O_WRONLY);
    if (fd < 0) {
        perror(path);
        return -1;
    }
    ssize_t len = strlen(value);
    ssize_t n = ::write(fd, value, len);
    ::close(fd);
    return (n == len) ? 0 : -1;
}

int MainWindow::export_gpio(Gpio &g) {
    if (g.exported) return 0;
    char buf[64];
    snprintf(buf, sizeof(buf), "%d", g.id);
    if (write_file("/sys/class/gpio/export", buf) == 0) {
        g.exported = true;
        usleep(100000); // 等待 export 完成
        return 0;
    }
    g.exported = true;
    return 0;
}

int MainWindow::unexport_gpio(Gpio &g) {
    if (!g.exported) return 0;
    char buf[64];
    snprintf(buf, sizeof(buf), "%d", g.id);
    write_file("/sys/class/gpio/unexport", buf);
    g.exported = false;
    return 0;
}

int MainWindow::set_direction(const Gpio &g, const char* dir) {
    char path[128];
    snprintf(path, sizeof(path), "/sys/class/gpio/gpio%d/direction", g.id);
    return write_file(path, dir);
}

int MainWindow::set_value(const Gpio &g, int v) {
    char path[128];
    snprintf(path, sizeof(path), "/sys/class/gpio/gpio%d/value", g.id);
    return write_file(path, v ? "1" : "0");
}

int MainWindow::get_value(const Gpio &g) {
    char path[128];
    snprintf(path, sizeof(path), "/sys/class/gpio/gpio%d/value", g.id);
    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0;
    char c = '0';
    ::read(fd, &c, 1);
    ::close(fd);
    return (c == '1') ? 1 : 0;
}

void MainWindow::ensure_export_one(int idx) {
    if (idx < 0 || idx >= 4) return;
    export_gpio(gpios[idx]);
    set_direction(gpios[idx], "out");
}

void MainWindow::ensure_export_all() {
    for (int i = 0; i < 4; i++) {
        ensure_export_one(i);
    }
}



void MainWindow::on_switchOn_clicked()
{
    switchOn=true;

    blinkTotalCount = 0; // 每次閃爍包含兩組交替
    blinkCurrentStep = 0;

    blinkTimer->start(20*(100-ui->horizontalSlider->value())); // 每 10*(100-value)ms 閃一次，可自行調整速度
}

void MainWindow::on_switchOff_clicked()
{
    switchOn=false;

    blinkTotalCount = 0;
    blinkCurrentStep = 0;

    blinkTimer->start(20*(100-ui->horizontalSlider->value())); // 每 10*(100-value)ms 閃一次，可自行調整速度
}

void MainWindow::on_progressBar_valueChanged(int value)
{
    blinkTimer->start(20*(100-value)); // 每 10*(100-value)ms 閃一次，可自行調整速度
}
