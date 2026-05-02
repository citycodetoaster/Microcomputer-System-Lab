#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QLabel>
#include <QShortcut>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    struct Gpio {
        int id;
        bool exported;
    };

    Gpio gpios[4];

private slots:
    void on_SwitchButton_clicked();   // 手動切換 LED
    void on_ShineButton_clicked();    // 啟動閃爍
    void handleBlinkTimeout();        // 定時器觸發

    void on_switchOn_clicked();

    void on_switchOff_clicked();

    void on_progressBar_valueChanged(int value);

private:
    Ui::MainWindow *ui;

    QTimer *blinkTimer;       // 計時器
    int blinkRemaining;       // 剩餘閃爍次數
    bool ledOn[4];            // 四顆 LED 狀態
    int blinkTotalCount = 0; // N 次閃爍，實際執行的次數是 2N（交替）
    int blinkCurrentStep = 0; // 記錄目前進行的步驟（第幾次閃）

    void setLabelPixmap(QLabel* lbl, bool on); // 更新圖片
    void updateLEDGroup(int group, bool on);

    bool switchOn = false;

    // GPIO 控制函數
    int write_file(const char* path, const char* value);
    int export_gpio(Gpio &g);
    int unexport_gpio(Gpio &g);
    int set_direction(const Gpio &g, const char* dir);
    int set_value(const Gpio &g, int v);
    void ensure_export_one(int idx);
    void ensure_export_all();
    int get_value(const Gpio &g); // 讀取 LED 狀態
};

#endif // MAINWINDOW_H
