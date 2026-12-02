#include "iconfactory.h"

#include <QByteArray>
#include <QHash>
#include <QPainter>
#include <QRectF>
#include <QSvgRenderer>

namespace IconFactory {
namespace {

const QHash<QString, QByteArray>& paths()
{
    static const QHash<QString, QByteArray> value{
        {QStringLiteral("external"), QByteArray(R"SVG(<path d="M14 4h6v6"/><path d="M20 4 10 14"/><path d="M17 13v6a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V8a1 1 0 0 1 1-1h6"/>)SVG")},
        {QStringLiteral("swap"), QByteArray(R"SVG(<path d="M4 8h15"/><path d="m15 4 4 4-4 4"/><path d="M20 16H5"/><path d="m9 12-4 4 4 4"/>)SVG")},
        {QStringLiteral("settings"), QByteArray(R"SVG(<circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1 0 2.83 2 2 0 0 1-2.83 0l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-2 2 2 2 0 0 1-2-2v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83 0 2 2 0 0 1 0-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1-2-2 2 2 0 0 1 2-2h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 0-2.83 2 2 0 0 1 2.83 0l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 2-2 2 2 0 0 1 2 2v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 0 2 2 0 0 1 0 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 2 2 2 2 0 0 1-2 2h-.09a1.65 1.65 0 0 0-1.51 1z"/>)SVG")},
        {QStringLiteral("trash"), QByteArray(R"SVG(<path d="M4 7h16"/><path d="M10 11v6M14 11v6"/><path d="m6 7 1 13h10l1-13"/><path d="M9 7V4h6v3"/>)SVG")},
        {QStringLiteral("minimize"), QByteArray(R"SVG(<path d="M5 18h14"/>)SVG")},
        {QStringLiteral("maximize"), QByteArray(R"SVG(<rect x="5" y="5" width="14" height="14" rx="1.5"/>)SVG")},
        {QStringLiteral("restore"), QByteArray(R"SVG(<rect x="8" y="4" width="12" height="12" rx="1.5"/><path d="M16 16v3a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V9a1 1 0 0 1 1-1h3"/>)SVG")},
        {QStringLiteral("close"), QByteArray(R"SVG(<path d="m6 6 12 12M18 6 6 18"/>)SVG")},
        {QStringLiteral("plus"), QByteArray(R"SVG(<rect x="3" y="3" width="18" height="18" rx="4"/><path d="M12 8v8M8 12h8"/>)SVG")},
        {QStringLiteral("play"), QByteArray(R"SVG(<path d="m8 5 11 7-11 7V5Z"/>)SVG")},
        {QStringLiteral("stop"), QByteArray(R"SVG(<rect x="6" y="4" width="4" height="16" rx="1.5"/><rect x="14" y="4" width="4" height="16" rx="1.5"/>)SVG")},
        {QStringLiteral("refresh"), QByteArray(R"SVG(<path d="M3 12a9 9 0 0 1 9-9 9.75 9.75 0 0 1 6.74 2.74L21 8"/><path d="M21 3v5h-5"/><path d="M21 12a9 9 0 0 1-9 9 9.75 9.75 0 0 1-6.74-2.74L3 16"/><path d="M8 16H3v5"/>)SVG")},
        {QStringLiteral("folder"), QByteArray(R"SVG(<path d="M3.5 7.5h6l2 2h9v9a1.5 1.5 0 0 1-1.5 1.5h-14A1.5 1.5 0 0 1 3.5 18.5v-11Z"/><path d="M3.5 9.5V6.8A1.8 1.8 0 0 1 5.3 5h4.2l2 2H18"/>)SVG")},
        {QStringLiteral("save"), QByteArray(R"SVG(<path d="M5 4h12l3 3v13H4V4h1Z"/><path d="M8 4v6h8V4M8 20v-6h8v6"/>)SVG")},
        {QStringLiteral("logout"), QByteArray(R"SVG(<path d="M10 5H5a1 1 0 0 0-1 1v12a1 1 0 0 0 1 1h5"/><path d="M14 8l4 4-4 4M18 12H9"/>)SVG")},
        {QStringLiteral("login"), QByteArray(R"SVG(<path d="M14 5h5a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1h-5"/><path d="m10 8-4 4 4 4M6 12h10"/>)SVG")},
        {QStringLiteral("download"), QByteArray(R"SVG(<path d="M12 3v12"/><path d="m7 10 5 5 5-5"/><path d="M4 19v2h16v-2"/>)SVG")},
        {QStringLiteral("palette"), QByteArray(R"SVG(<path d="M12 3a9 9 0 1 0 0 18h1.2a1.8 1.8 0 0 0 1.4-3c-.9-1.1-.1-2.7 1.3-2.7H18a3 3 0 0 0 3-3A9 9 0 0 0 12 3Z"/><circle cx="7.5" cy="11" r="1"/><circle cx="10" cy="7.5" r="1"/><circle cx="15" cy="7.5" r="1"/><circle cx="17" cy="11" r="1"/>)SVG")},
        {QStringLiteral("image"), QByteArray(R"SVG(<rect x="3.5" y="4.5" width="17" height="15" rx="2"/><circle cx="9" cy="10" r="1.5"/><path d="m5 17 5-5 3.5 3.5 2.5-2.5 3 3"/>)SVG")},
        {QStringLiteral("github"), QByteArray(R"SVG(<path d="M9 19c-4 .9-4-2-5-2.5M14 21v-3.1a2.7 2.7 0 0 0-.8-2.1c2.7-.3 5.5-1.3 5.5-6A4.7 4.7 0 0 0 17.4 6.5 4.3 4.3 0 0 0 17.3 3S16.3 2.7 14 4.2a12.4 12.4 0 0 0-5 0C6.7 2.7 5.7 3 5.7 3a4.3 4.3 0 0 0-.1 3.5 4.7 4.7 0 0 0-1.3 3.3c0 4.7 2.8 5.7 5.5 6A2.7 2.7 0 0 0 9 18v3"/>)SVG")},
        {QStringLiteral("channels"), QByteArray(R"SVG(<rect x="3.5" y="4" width="7" height="7" rx="1.4"/><rect x="13.5" y="4" width="7" height="7" rx="1.4"/><rect x="3.5" y="14" width="7" height="7" rx="1.4"/><rect x="13.5" y="14" width="7" height="7" rx="1.4"/>)SVG")},
        {QStringLiteral("drops"), QByteArray(R"SVG(<path d="M12 3.5c2.6 3.3 6.5 7.3 6.5 11.1a6.5 6.5 0 0 1-13 0C5.5 10.8 9.4 6.8 12 3.5Z"/><path d="M9 15.5a3 3 0 0 0 3 3"/>)SVG")},
        {QStringLiteral("followers"), QByteArray(R"SVG(<circle cx="9" cy="8" r="3"/><path d="M3.5 19a5.5 5.5 0 0 1 11 0"/><path d="M16 5.5a3 3 0 0 1 0 5.8M17 14a4.5 4.5 0 0 1 3.5 4.4"/>)SVG")},
        {QStringLiteral("bets"), QByteArray(R"SVG(<path d="M4 19V5M4 19h16"/><path d="m6.5 15 4-4 3 2 5-6"/><path d="M15.5 7H19v3.5"/>)SVG")},
        {QStringLiteral("events"), QByteArray(R"SVG(<path d="M5 4h14v16H5z"/><path d="M8 8h8M8 12h8M8 16h5"/>)SVG")},
        {QStringLiteral("about"), QByteArray(R"SVG(<circle cx="12" cy="12" r="9"/><path d="M12 11v5M12 7.5h.01"/>)SVG")},
        {QStringLiteral("list"), QByteArray(R"SVG(<path d="M9 6h11M9 12h11M9 18h11"/><path d="M4 6h.01M4 12h.01M4 18h.01"/>)SVG")},
        {QStringLiteral("inventory"), QByteArray(R"SVG(<path d="m4 8 8-4 8 4-8 4-8-4Z"/><path d="M4 8v8l8 4 8-4V8M12 12v8"/>)SVG")},
        {QStringLiteral("gift"), QByteArray(R"SVG(<path d="M4 10h16v10H4zM3 7h18v3H3z"/><path d="M12 7v13"/><path d="M12 7H8.5a2 2 0 1 1 2-2c0 1.1 1.5 2 1.5 2ZM12 7h3.5a2 2 0 1 0-2-2c0 1.1-1.5 2-1.5 2Z"/>)SVG")},
        {QStringLiteral("check"), QByteArray(R"SVG(<path d="m5 12 4.5 4.5L19 7"/>)SVG")},
        {QStringLiteral("power"), QByteArray(R"SVG(<path d="M12 3v9"/><path d="M6.3 6.8a8 8 0 1 0 11.4 0"/>)SVG")},
        {QStringLiteral("coin"), QByteArray(R"SVG(<ellipse cx="12" cy="7" rx="8" ry="3.5"/><path d="M4 7v10c0 1.9 3.6 3.5 8 3.5s8-1.6 8-3.5V7M4 12c0 1.9 3.6 3.5 8 3.5s8-1.6 8-3.5"/>)SVG")},
        {QStringLiteral("search"), QByteArray(R"SVG(<circle cx="10.8" cy="10.8" r="6.8"/><path d="m16 16 5 5"/>)SVG")},
        {QStringLiteral("chevron"), QByteArray(R"SVG(<path d="m9 18 6-6-6-6"/>)SVG")},
        {QStringLiteral("chevron-down"), QByteArray(R"SVG(<path d="m6 9 6 6 6-6"/>)SVG")},
        {QStringLiteral("shield"), QByteArray(R"SVG(<path d="M12 22s8-4 8-11V5l-8-3-8 3v6c0 7 8 11 8 11z"/><path d="m9 12 2 2 4-4"/>)SVG")},
        {QStringLiteral("clock"), QByteArray(R"SVG(<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>)SVG")},
        {QStringLiteral("filter"), QByteArray(R"SVG(<path d="M4 6h16M7 12h10m-7 6h4"/>)SVG")},
        {QStringLiteral("check-all"), QByteArray(R"SVG(<path d="m3 7 3 3 6-6"/><path d="M14 7h7"/><path d="m3 17 3 3 6-6"/><path d="M14 17h7"/>)SVG")},
        {QStringLiteral("collapse"), QByteArray(R"SVG(<path d="m7 10 5-5 5 5"/><path d="m7 19 5-5 5 5"/>)SVG")},
        {QStringLiteral("folder-check"), QByteArray(R"SVG(<path d="M3 7a2 2 0 0 1 2-2h5l2 2h7a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/><path d="m9 14 2 2 4-4"/>)SVG")},
        {QStringLiteral("copy"), QByteArray(R"SVG(<rect x="8" y="8" width="12" height="12" rx="2"/><path d="M16 8V5a1 1 0 0 0-1-1H5a1 1 0 0 0-1 1v10a1 1 0 0 0 1 1h3"/>)SVG")},
        {QStringLiteral("branch"), QByteArray(R"SVG(<path d="M4 8h15"/><path d="m15 4 4 4-4 4"/><path d="M20 16H5"/><path d="m9 12-4 4 4 4"/>)SVG")},
        {QStringLiteral("repo"), QByteArray(R"SVG(<rect x="3.5" y="4" width="7" height="7" rx="1.4"/><rect x="13.5" y="4" width="7" height="7" rx="1.4"/><rect x="3.5" y="14" width="7" height="7" rx="1.4"/><rect x="13.5" y="14" width="7" height="7" rx="1.4"/>)SVG")},
        {QStringLiteral("folder-open"), QByteArray(R"SVG(<path d="M3.5 7.5h6l2 2h9v9a1.5 1.5 0 0 1-1.5 1.5h-14A1.5 1.5 0 0 1 3.5 18.5v-11Z"/><path d="M3.5 9.5V6.8A1.8 1.8 0 0 1 5.3 5h4.2l2 2H18"/>)SVG")},
        {QStringLiteral("file"), QByteArray(R"SVG(<path d="M9 6h11M9 12h11M9 18h11"/><path d="M4 6h.01M4 12h.01M4 18h.01"/>)SVG")},
        {QStringLiteral("history"), QByteArray(R"SVG(<path d="M5 4h14v16H5z"/><path d="M8 8h8M8 12h8M8 16h5"/>)SVG")},
        {QStringLiteral("package"), QByteArray(R"SVG(<path d="m4 8 8-4 8 4-8 4-8-4Z"/><path d="M4 8v8l8 4 8-4V8M12 12v8"/>)SVG")},
        {QStringLiteral("info"), QByteArray(R"SVG(<circle cx="12" cy="12" r="9"/><path d="M12 11v5M12 7.5h.01"/>)SVG")}
    };
    return value;
}

}

QPixmap pixmap(const QString& name, const QColor& color, int size, qreal scale)
{
    const qreal factor = qMax<qreal>(1.0, scale);
    const int physical = qMax(1, qRound(size * factor));
    const QByteArray path = paths().value(name, paths().value(QStringLiteral("file")));
    const QString svg = QStringLiteral(
        "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24' "
        "fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>%2</svg>"
    ).arg(color.name(), QString::fromUtf8(path));
    QSvgRenderer renderer(svg.toUtf8());
    QPixmap result(physical, physical);
    result.setDevicePixelRatio(factor);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    renderer.render(&painter, QRectF(0, 0, size, size));
    return result;
}

QIcon icon(const QString& name, const QColor& color, int size)
{
    return QIcon(pixmap(name, color, size, 1.0));
}

}
