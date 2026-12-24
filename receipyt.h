#ifndef RECEIPYT_H
#define RECEIPYT_H

#include <QWidget>

namespace Ui {
class receipyt;
}

class receipyt : public QWidget
{
    Q_OBJECT

public:
    explicit receipyt(QWidget *parent = nullptr);
    ~receipyt();

private:
    Ui::receipyt *ui;
};

#endif // RECEIPYT_H
