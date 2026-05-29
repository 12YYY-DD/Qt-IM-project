#include "share.h"
#include "ui_share.h"

share::share(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::share)
{
    ui->setupUi(this);
}

share::~share()
{
    delete ui;
}

void share::on_allSelect_PB_clicked()
{

}
