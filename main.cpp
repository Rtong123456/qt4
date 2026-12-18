#include "clientwindow.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QStyleFactory>

static void applyLightPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(0xf4, 0xf6, 0xfb));
    palette.setColor(QPalette::WindowText, QColor(0x1f, 0x27, 0x33));
    palette.setColor(QPalette::Base, QColor(Qt::white));
    palette.setColor(QPalette::AlternateBase, QColor(0xf7, 0xf9, 0xfc));
    palette.setColor(QPalette::Text, QColor(0x1f, 0x27, 0x33));
    palette.setColor(QPalette::Button, QColor(Qt::white));
    palette.setColor(QPalette::ButtonText, QColor(0x1f, 0x27, 0x33));
    palette.setColor(QPalette::Highlight, QColor(0x2d, 0x7f, 0xf9));
    palette.setColor(QPalette::HighlightedText, QColor(Qt::white));
    palette.setColor(QPalette::ToolTipBase, QColor(Qt::white));
    palette.setColor(QPalette::ToolTipText, QColor(0x1f, 0x27, 0x33));
    palette.setColor(QPalette::PlaceholderText, QColor(0xa8, 0xb0, 0xbd));
    QApplication::setPalette(palette);
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("ChatRoomClient"));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    applyLightPalette();

    QFont font(QStringLiteral("Microsoft YaHei UI"), 10);
    app.setFont(font);

    ClientWindow window;
    window.show();
    return app.exec();
}