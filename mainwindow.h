#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDate>
#include <QTime>
#include <QString>
#include <QVector>
#include <QWidget>
#include <QNetworkAccessManager>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class QTextBrowser;

struct MenuItem {
    QString name;
    int qty = 0;
    int unitPrice = 0;
    int lineTotal = 0;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    // Navigation
    void onPlaceOrderClicked();
    void onBookTableClicked();
    void onMenuBackClicked();
    void onMenuFinishClicked();
    void onBackToMenuClicked();
    void onConfirmOrderClicked();
    void onConfirmBookingClicked();
    void onBackHomeClicked();

private:
    Ui::MainWindow *ui;

    // ── pages (pointers into stackedWidget) ──
    QWidget *m_loginPage     = nullptr;
    QWidget *m_menuPage      = nullptr;
    QWidget *m_orderPage     = nullptr;
    QWidget *m_booktablePage = nullptr;
    QWidget *m_receiptPage   = nullptr;
    QWidget *m_aiPage        = nullptr;

    // ── data ──
    QString m_name, m_phone;
    QString m_address, m_street, m_apartment;
    int     m_guests = 0;
    QDate   m_date;
    QTime   m_time;
    QVector<MenuItem> m_items;
    int     m_total = 0;
    bool    m_isBooking = false;

    // ── OpenAI ──
    QNetworkAccessManager m_openaiManager;

    // ── helpers ──
    void setupPages();
    void setupValidators();
    void connectButtons();
    void applyBackground();

    void readLogin();
    void readBooking();
    void readAddress();
    void fillOrderPage();
    QVector<MenuItem> extractItems();
    void showReceipt();
    QString buildReceiptText();

    void sendToOpenAI(const QString &userText, QTextBrowser *chatBrowser);
};

#endif // MAINWINDOW_H