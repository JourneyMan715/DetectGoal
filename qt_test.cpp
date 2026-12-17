#include<QtWidgets/qapplication.h>
#include<QtWidgets/QLabel>

int main(int argc,char**argv){
    QApplication app(argc,argv);
    QLabel label("Qt Ok");
    label.resize(400,200);
    label.show();
    return app.exec();
}
