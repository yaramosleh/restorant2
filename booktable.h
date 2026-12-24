#ifndef BOOKTABLE_H
#define BOOKTABLE_H

#include <QWidget>

namespace Ui {
class booktable;
}

class booktable : public QWidget
{
    Q_OBJECT

public:
    explicit booktable(QWidget *parent = nullptr);
    ~booktable();

private:
    Ui::booktable *ui;
};

#endif // BOOKTABLE_H
