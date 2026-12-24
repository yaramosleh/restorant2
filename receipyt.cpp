#include "receipyt.h"
#include "ui_receipyt.h"

receipyt::receipyt(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::receipyt)
{
    ui->setupUi(this);
}

receipyt::~receipyt()
{
    delete ui;
}
