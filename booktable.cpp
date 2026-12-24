#include "booktable.h"
#include "ui_booktable.h"

booktable::booktable(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::booktable)
{
    ui->setupUi(this);
}

booktable::~booktable()
{
    delete ui;
}
