#include "mainwindow.h"
#include "ui_mainwindow.h"

#include <QAbstractButton>
#include <QCoreApplication>
#include <QDate>
#include <QDateEdit>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QTimeEdit>

#include <algorithm>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

// Extract the first "NNN LE" price found in a string
static int priceFromText(const QString &txt)
{
    QRegularExpression re(R"((\d+)\s*LE)", QRegularExpression::CaseInsensitiveOption);
    auto m = re.match(txt);
    return m.hasMatch() ? m.captured(1).toInt() : 0;
}

// Find the background image next to the exe
static QString findBgPath()
{
    QDir dir(QCoreApplication::applicationDirPath());
    for (const QString &name : {"bg.png","bg.jpg","bg.jpeg","bg.bmp"})
        if (QFileInfo::exists(dir.filePath(name)))
            return dir.filePath(name);

    // fallback: any image in the folder
    const auto list = dir.entryList({"*.png","*.jpg","*.jpeg","*.bmp"}, QDir::Files);
    return list.isEmpty() ? QString() : dir.filePath(list.first());
}

// Stretch a pixmap over a QLabel (background label trick)
static void applyBgLabel(QLabel *lbl, const QPixmap &bg)
{
    if (!lbl || bg.isNull()) return;
    lbl->setGeometry(lbl->parentWidget()->rect());
    lbl->setScaledContents(false);
    lbl->setAttribute(Qt::WA_TransparentForMouseEvents);
    lbl->setPixmap(bg.scaled(lbl->parentWidget()->size(),
                             Qt::KeepAspectRatioByExpanding,
                             Qt::SmoothTransformation));
    lbl->lower();
}

// first thing after run
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setupPages();
    setupValidators();
    connectButtons();

    // Apply background after the window is fully shown
    QTimer::singleShot(0,   this, [this]{ applyBackground(); });
    QTimer::singleShot(300, this, [this]{ applyBackground(); });

    // Re-apply whenever the page changes
    connect(ui->stackedWidget, &QStackedWidget::currentChanged,
            this, [this]{ QTimer::singleShot(50, this, [this]{ applyBackground(); }); });
}

MainWindow::~MainWindow() { delete ui; }

//  Setup

void MainWindow::setupPages()
{
    auto *stack = ui->stackedWidget;

    // Find each page by objectName set in Qt Designer
    m_loginPage     = stack->findChild<QWidget*>("loginpage");
    m_menuPage      = stack->findChild<QWidget*>("menuPage");
    m_orderPage     = stack->findChild<QWidget*>("orderPage");
    m_receiptPage   = stack->findChild<QWidget*>("receiptPage");
    m_aiPage        = stack->findChild<QWidget*>("aiPage");

    // booktablePage – name may vary, search by prefix
    for (int i = 0; i < stack->count(); ++i) {
        QWidget *w = stack->widget(i);
        if (w && w->objectName().startsWith("booktable", Qt::CaseInsensitive)) {
            m_booktablePage = w;
            break;
        }
    }

    if (!m_loginPage || !m_menuPage || !m_orderPage ||
        !m_booktablePage || !m_receiptPage)
        qWarning("setupPages: one or more pages not found – check objectNames!");

    if (!m_aiPage)
        qWarning("setupPages: aiPage not found – AI chat will be disabled!");
}

// Only digits, max length
void MainWindow::setupValidators()
{
    auto applyDigits = [](QLineEdit *e, int maxLen) {
        if (!e) return;

        e->setValidator(new QRegularExpressionValidator(
            QRegularExpression("^\\d*$"), e));
        e->setMaxLength(maxLen);
    };

    if (m_loginPage)
        applyDigits(m_loginPage->findChild<QLineEdit*>("phoneEdit_5"), 11);
    if (m_orderPage)
        applyDigits(m_orderPage->findChild<QLineEdit*>("phoneEdit_6"), 11);
}

void MainWindow::connectButtons()
{
    // ── Login page ──
    if (m_loginPage) {
        auto *orderBtn = m_loginPage->findChild<QAbstractButton*>("orderToolButton_5");
        auto *bookBtn  = m_loginPage->findChild<QAbstractButton*>("reserveToolButton_5");
        auto *aiBtn    = m_loginPage->findChild<QAbstractButton*>("aiButton");

        if (orderBtn) connect(orderBtn, &QAbstractButton::clicked,
                    this, &MainWindow::onPlaceOrderClicked);
        if (bookBtn)  connect(bookBtn,  &QAbstractButton::clicked,
                    this, &MainWindow::onBookTableClicked);

        // AI button on login page
        if (aiBtn && m_aiPage) {
            connect(aiBtn, &QAbstractButton::clicked, this, [this]() {
                ui->stackedWidget->setCurrentWidget(m_aiPage);
            });
        }
    }

    // ── Menu page ──
    if (m_menuPage) {
        // Find BACK / FINISH by text (designer may rename them)
        for (auto *btn : m_menuPage->findChildren<QAbstractButton*>()) {
            QString t = btn->text().trimmed().toUpper();
            if (t == "BACK")   connect(btn, &QAbstractButton::clicked,
                        this, &MainWindow::onMenuBackClicked);
            if (t == "FINISH") connect(btn, &QAbstractButton::clicked,
                        this, &MainWindow::onMenuFinishClicked);
        }

        // Optional: open AI page if you have a button named aiButton here too
        if (m_aiPage) {
            if (auto *aiBtn = m_menuPage->findChild<QAbstractButton*>("aiButton")) {
                connect(aiBtn, &QAbstractButton::clicked, this, [this]() {
                    ui->stackedWidget->setCurrentWidget(m_aiPage);
                });
            }
        }
    }

    // ── Order page ──
    if (m_orderPage) {
        auto *backBtn    = m_orderPage->findChild<QPushButton*>("backToMenuButton");
        auto *confirmBtn = m_orderPage->findChild<QPushButton*>("confirmOrderButton");
        if (backBtn)    connect(backBtn,    &QPushButton::clicked,
                    this, &MainWindow::onBackToMenuClicked);
        if (confirmBtn) connect(confirmBtn, &QPushButton::clicked,
                    this, &MainWindow::onConfirmOrderClicked);
    }

    // ── Book-table page ──
    if (m_booktablePage) {
        // Try by objectName first, then by text
        auto *confirmBtn = m_booktablePage->findChild<QPushButton*>("pushButton_5");
        if (!confirmBtn)
            for (auto *btn : m_booktablePage->findChildren<QPushButton*>())
                if (btn->text().trimmed().toLower().contains("confirm booking")) {
                    confirmBtn = btn; break;
                }
        if (confirmBtn) connect(confirmBtn, &QPushButton::clicked,
                    this, &MainWindow::onConfirmBookingClicked);
    }

    // ── Receipt page ──
    if (m_receiptPage) {
        auto *backBtn = m_receiptPage->findChild<QPushButton*>("pushButton_6");
        if (!backBtn)
            for (auto *btn : m_receiptPage->findChildren<QPushButton*>())
                if (btn->text().trimmed().toLower().contains("back home")) {
                    backBtn = btn; break;
                }
        if (backBtn) connect(backBtn, &QPushButton::clicked,
                    this, &MainWindow::onBackHomeClicked);
    }

    // ── AI page ──
    if (m_aiPage) {
        auto *backBtn = m_aiPage->findChild<QPushButton*>("backButton");
        auto *sendBtn = m_aiPage->findChild<QPushButton*>("sendButton");
        auto *msgEdit = m_aiPage->findChild<QLineEdit*>("messageEdit");
        auto *chatBox = m_aiPage->findChild<QTextBrowser*>("chatBrowser");

        if (backBtn) {
            connect(backBtn, &QPushButton::clicked, this, [this]() {
                // رجوع للّوجن لأننا فتحنا AI من الصفحة دي
                ui->stackedWidget->setCurrentWidget(m_loginPage ? m_loginPage : m_menuPage);
            });
        }

        if (sendBtn && msgEdit && chatBox) {
            connect(sendBtn, &QPushButton::clicked, this, [this, msgEdit, chatBox]() {
                const QString text = msgEdit->text().trimmed();
                if (text.isEmpty())
                    return;

                chatBox->append("<b>You:</b> " + text.toHtmlEscaped());
                msgEdit->clear();
                sendToOpenAI(text, chatBox);
            });
        }
    }
}

// ── Background ────────────────────────────────────────
void MainWindow::applyBackground()
{
    const QString path = findBgPath();
    if (path.isEmpty()) return;

    QPixmap bg(path);
    if (bg.isNull()) return;

    struct { QWidget *page; const char *lblName; } pages[] ={
                 { m_loginPage,     "logback"     },
                 { m_menuPage,      "menuback"    },
                 { m_orderPage,     "orderback"   },
                 { m_booktablePage, "bookback"    },
                 { m_receiptPage,   "receiptback" },
                 };

    for (auto &p : pages)
        if (p.page)
            applyBgLabel(p.page->findChild<QLabel*>(p.lblName), bg);
}

void MainWindow::onPlaceOrderClicked()
{
    readLogin();
    // don't continue if (phone,name) are not found
    if (m_name.isEmpty() || m_phone.isEmpty()) {
        QMessageBox::warning(this, "Missing Info",
                             "Please enter your Name and Phone Number.");
        return;
    }

    m_isBooking = false;
    m_items.clear();
    m_total = 0;
    ui->stackedWidget->setCurrentWidget(m_menuPage);
}

void MainWindow::onBookTableClicked()
{
    readLogin();
    // Validation
    if (m_name.isEmpty() || m_phone.isEmpty()) {
        QMessageBox::warning(this, "Missing Info",
                             "Please enter your Name and Phone Number.");
        return;
    }
    m_isBooking = true;
    ui->stackedWidget->setCurrentWidget(m_booktablePage);
}

void MainWindow::onMenuBackClicked()
{
    ui->stackedWidget->setCurrentWidget(m_loginPage);
}

void MainWindow::onMenuFinishClicked()
{
    m_items = extractItems();
    m_total = 0;

    for (const auto &it : m_items) m_total += it.lineTotal;

    if (m_isBooking) {
        showReceipt();          // booking path: menu → receipt
    } else {
        fillOrderPage();
        ui->stackedWidget->setCurrentWidget(m_orderPage);
    }
}

void MainWindow::onBackToMenuClicked()
{
    ui->stackedWidget->setCurrentWidget(m_menuPage);
}

void MainWindow::onConfirmOrderClicked()
{
    readAddress();
    if (m_address.isEmpty()) {
        QMessageBox::warning(this, "Missing Info", "Please enter your Address.");
        return;
    }
    showReceipt();
}

void MainWindow::onConfirmBookingClicked()
{
    readBooking();
    if (m_guests <= 0) {
        QMessageBox::warning(this, "Missing Info", "Please enter number of guests.");
        return;
    }
    ui->stackedWidget->setCurrentWidget(m_menuPage);
}

void MainWindow::onBackHomeClicked()
{
    // Reset everything (data)
    m_items.clear();
    m_total     = 0;
    m_isBooking = false;
    ui->stackedWidget->setCurrentWidget(m_loginPage);
}

// ═══════════════════════════════════════════════════════
//  Data helpers
// ═══════════════════════════════════════════════════════

void MainWindow::readLogin()
{
    if (!m_loginPage) return;
    auto *nameE  = m_loginPage->findChild<QLineEdit*>("nameEdit_5");
    auto *phoneE = m_loginPage->findChild<QLineEdit*>("phoneEdit_5");
    m_name  = nameE  ? nameE->text().trimmed()  : "";
    m_phone = phoneE ? phoneE->text().trimmed() : "";
}

void MainWindow::readBooking()
{
    if (!m_booktablePage) return;
    auto *spin  = m_booktablePage->findChild<QSpinBox*>  ("spinBox");
    auto *dateE = m_booktablePage->findChild<QDateEdit*> ("dateEdit");
    auto *timeE = m_booktablePage->findChild<QTimeEdit*> ("timeEdit");
    m_guests = spin  ? spin->value()  : 0;
    m_date   = dateE ? dateE->date()  : QDate::currentDate();
    m_time   = timeE ? timeE->time()  : QTime::currentTime();
}

void MainWindow::readAddress()
{
    if (!m_orderPage) return;

    // Collect all addressEdit_N line-edits sorted by suffix number
    QVector<QLineEdit*> edits;
    for (auto *e : m_orderPage->findChildren<QLineEdit*>())
        if (e->objectName().startsWith("addressEdit", Qt::CaseInsensitive))
            edits.append(e);

    std::sort(edits.begin(), edits.end(), [](QLineEdit *a, QLineEdit *b) {
        auto suffix = [](QLineEdit *e) {
            QRegularExpression re("(\\d+)$");
            auto m = re.match(e->objectName());
            return m.hasMatch() ? m.captured(1).toInt() : 0;
        };
        return suffix(a) < suffix(b);
    });

    m_address   = edits.size() > 0 ? edits[0]->text().trimmed() : "";
    m_street    = edits.size() > 1 ? edits[1]->text().trimmed() : "";
    m_apartment = edits.size() > 2 ? edits[2]->text().trimmed() : "";
}

void MainWindow::fillOrderPage()
{
    if (!m_orderPage) return;
    auto *nameE  = m_orderPage->findChild<QLineEdit*>("nameEdit_6");
    auto *phoneE = m_orderPage->findChild<QLineEdit*>("phoneEdit_6");
    if (nameE)  nameE->setText(m_name);
    if (phoneE) phoneE->setText(m_phone);
}

// ── Extract menu items from QSpinBox widgets ──────────
QVector<MenuItem> MainWindow::extractItems()
{
    QVector<MenuItem> items;
    if (!m_menuPage) return items;

    for (auto *spin : m_menuPage->findChildren<QSpinBox*>()) {
        const int qty = spin->value();
        if (qty <= 0) continue;

        // Walk up to the nearest QFrame (each item lives in its own frame)
        QWidget *frame = spin;
        while (frame && !qobject_cast<QFrame*>(frame))
            frame = frame->parentWidget();
        if (!frame) frame = spin->parentWidget();
        if (!frame) continue;

        // ── Name from the first non-empty QTextBrowser ──
        QString name;
        for (auto *tb : frame->findChildren<QTextBrowser*>()) {
            QString t = tb->toPlainText().trimmed();
            if (!t.isEmpty()) { name = t.section('\n', 0, 0).trimmed(); break; }
        }

        // ── Price from QLabel or QTextBrowser ──
        int price = 0;
        for (auto *lbl : frame->findChildren<QLabel*>()) {
            price = priceFromText(lbl->text());
            if (price > 0) break;
        }
        if (price == 0)
            for (auto *tb : frame->findChildren<QTextBrowser*>()) {
                price = priceFromText(tb->toPlainText());
                if (price > 0) break;
            }

        items.push_back({ name.isEmpty() ? "Item" : name, qty, price, price * qty });
    }
    return items;
}

// ═══════════════════════════════════════════════════════
//  Receipt
// ═══════════════════════════════════════════════════════

QString MainWindow::buildReceiptText()
{
    // Items section
    QString itemsText;
    for (const auto &it : m_items) {
        if (it.qty <= 0) continue;
        itemsText += QString("• %1  x%2").arg(it.name).arg(it.qty);
        if (it.unitPrice > 0)
            itemsText += QString("  =  %1 LE").arg(it.lineTotal);
        itemsText += "\n";
    }

    // Location / booking section
    QString detailsText;
    if (m_isBooking) {
        detailsText += QString("Guests : %1\n").arg(m_guests);
        if (m_date.isValid())
            detailsText += QString("Date   : %1\n").arg(m_date.toString("dd/MM/yyyy"));
        if (m_time.isValid())
            detailsText += QString("Time   : %1").arg(m_time.toString("hh:mm AP"));
    } else {
        detailsText  = m_address   + "\n";
        detailsText += m_street    + "\n";
        detailsText += m_apartment;
    }

    return itemsText.trimmed() + "||" + detailsText.trimmed();
}

void MainWindow::showReceipt()
{
    if (!m_receiptPage) return;

    // Split the combined text
    QString combined = buildReceiptText();
    QStringList parts = combined.split("||");
    QString itemsTxt   = parts.value(0);
    QString detailsTxt = parts.value(1);

    // Fill labels – keep original objectNames from your .ui file
    auto set = [&](const char *name, const QString &val) {
        auto *lbl = m_receiptPage->findChild<QLabel*>(name);
        if (lbl) lbl->setText(val);
    };

    // set every data i have entered in there place in receipt
    set("label_47", m_name);
    set("label_48", m_phone);
    set("label_49", itemsTxt);
    set("label_50", detailsTxt);
    set("label_51", QString("Total : %1 LE").arg(m_total));
    set("label_52", m_isBooking ? "Table Reservation Confirmed" : "");
    set("label_53", m_isBooking ? "Thank You For Your Reservation :)"
                                : "Thank You :)");
    set("label_54", QDate::currentDate().toString("ddd dd MMM yyyy"));

    ui->stackedWidget->setCurrentWidget(m_receiptPage);
}

// ═══════════════════════════════════════════════════════
//  OpenAI
// ═══════════════════════════════════════════════════════

void MainWindow::sendToOpenAI(const QString &userText, QTextBrowser *chatBrowser)
{
    if (!chatBrowser)
        return;

    const QString apiKey = qEnvironmentVariable("OPENAI_API_KEY");

    if (apiKey.isEmpty()) {
        chatBrowser->append("<b style='color:red'>System:</b> OPENAI_API_KEY is not set.");
        return;
    }

    QNetworkRequest req(QUrl("https://api.openai.com/v1/chat/completions"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Authorization", QByteArray("Bearer ") + apiKey.toUtf8());

    QJsonObject body;
    body["model"] = "gpt-4o-mini";
    body["temperature"] = 0.4;

    QJsonArray messages;
    messages.append(QJsonObject{
        {"role", "system"},
        {"content", "You are a helpful assistant for a restaurant management app. Reply in Arabic, clearly and briefly."}
    });
    messages.append(QJsonObject{
        {"role", "user"},
        {"content", userText}
    });

    body["messages"] = messages;

    QNetworkReply *reply = m_openaiManager.post(req, QJsonDocument(body).toJson());

    connect(reply, &QNetworkReply::finished, this, [this, reply, chatBrowser]() {
        QByteArray raw = reply->readAll();

        if (reply->error() != QNetworkReply::NoError) {
            chatBrowser->append("<b style='color:red'>AI Error:</b> " + reply->errorString().toHtmlEscaped());
            chatBrowser->append("<pre>" + QString::fromUtf8(raw).toHtmlEscaped() + "</pre>");
            reply->deleteLater();
            return;
        }

        QJsonObject json = QJsonDocument::fromJson(raw).object();
        QString answer;

        QJsonArray choices = json.value("choices").toArray();
        if (!choices.isEmpty()) {
            answer = choices.first().toObject()
            .value("message").toObject()
                .value("content").toString().trimmed();
        }

        if (answer.isEmpty())
            answer = "مفيش رد واضح من OpenAI.";

        chatBrowser->append("<b>AI:</b> " + answer.toHtmlEscaped());
        reply->deleteLater();
    });
}