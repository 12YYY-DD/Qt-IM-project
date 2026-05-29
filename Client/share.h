#ifndef SHARE_H
#define SHARE_H

#include <QWidget>

namespace Ui {
class share;
}

class share : public QWidget
{
    Q_OBJECT

public:
    explicit share(QWidget *parent = nullptr);
    ~share();

private slots:
    void on_allSelect_PB_clicked();

private:
    Ui::share *ui;
};

#endif // SHARE_H
