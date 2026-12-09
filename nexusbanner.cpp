#include "nexusbanner.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QtMath>

namespace {
const QColor kGold(200, 170, 110);
const QColor kGoldBright(240, 214, 140);
const QColor kHextech(10, 200, 185);
}

NexusBanner::NexusBanner(QWidget *parent)
    : QFrame(parent)
{
    QRandomGenerator rng(20260101u);
    const int count = 46;
    motes.reserve(count);
    for (int i = 0; i < count; ++i) {
        Mote m;
        m.x = rng.generateDouble();
        m.y = rng.generateDouble();
        m.speed = 0.05 + rng.generateDouble() * 0.16;
        m.size = 1.0 + rng.generateDouble() * 2.4;
        m.phase = rng.generateDouble() * 6.2831853;
        m.gold = rng.bounded(3) != 0;
        motes.append(m);
    }

    frameTimer.setInterval(33);  // ~30 FPS
    connect(&frameTimer, &QTimer::timeout, this, [this]() {
        const qint64 now = clock.elapsed();
        const double dt = static_cast<double>(now - lastTickMs) / 1000.0;
        lastTickMs = now;
        for (Mote &m : motes) {
            m.y -= m.speed * dt;
            m.x += qSin(now / 1200.0 + m.phase) * 0.012 * dt;
            if (m.y < -0.05) {
                m.y = 1.05;
                m.x = QRandomGenerator::global()->generateDouble();
            }
        }
        update();
    });
}

void NexusBanner::showEvent(QShowEvent *event)
{
    QFrame::showEvent(event);
    if (!clock.isValid()) {
        clock.start();
    }
    lastTickMs = clock.elapsed();
    frameTimer.start();
}

void NexusBanner::hideEvent(QHideEvent *event)
{
    QFrame::hideEvent(event);
    frameTimer.stop();
}

void NexusBanner::drawNexusCrystal(QPainter &p, const QPointF &c, double r, double t) const
{
    const double pulse = 0.5 + 0.5 * qSin(t * 2.2);  // 0..1

    // Halo exterior pulsante
    QRadialGradient halo(c, r * (2.6 + 0.5 * pulse));
    halo.setColorAt(0.0, QColor(10, 200, 185, int(120 + 80 * pulse)));
    halo.setColorAt(0.45, QColor(10, 120, 160, int(40 + 30 * pulse)));
    halo.setColorAt(1.0, QColor(10, 40, 70, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(c, r * 3.2, r * 3.2);

    // Anillos orbitales (inclinados) con segmentos dorados
    p.setBrush(Qt::NoBrush);
    for (int ring = 0; ring < 2; ++ring) {
        const double rr = r * (1.55 + 0.45 * ring);
        const double tilt = ring == 0 ? 0.32 : 0.22;
        const double dir = ring == 0 ? 1.0 : -1.0;
        const double spin = dir * t * (55.0 + 25.0 * ring);
        QPen pen(ring == 0 ? kGoldBright : kHextech, 1.6);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        QRectF box(c.x() - rr, c.y() - rr * tilt, rr * 2.0, rr * 2.0 * tilt);
        for (int seg = 0; seg < 3; ++seg) {
            const double startDeg = spin + seg * 120.0;
            p.drawArc(box, int(startDeg * 16.0), int(62 * 16));
        }
    }

    // Cristal: rombo alargado con rotacion simulada (compresion horizontal)
    const double angle = t * 1.15;
    const double sx = qAbs(qCos(angle)) * 0.78 + 0.22;
    const double top = r * 1.35;
    const double bottom = r * 1.35;
    const double mid = r * 0.85 * sx;

    QPolygonF outer;
    outer << QPointF(c.x(), c.y() - top)
          << QPointF(c.x() + mid, c.y())
          << QPointF(c.x(), c.y() + bottom)
          << QPointF(c.x() - mid, c.y());

    QLinearGradient body(c.x() - mid, c.y() - top, c.x() + mid, c.y() + bottom);
    body.setColorAt(0.0, QColor(150, 255, 245, 235));
    body.setColorAt(0.5, QColor(10, 190, 190, 235));
    body.setColorAt(1.0, QColor(8, 70, 110, 235));
    p.setBrush(body);
    p.setPen(QPen(kGoldBright, 1.4));
    p.drawPolygon(outer);

    // Faceta interna que da sensacion de giro
    const double facet = mid * qCos(angle);
    QPolygonF inner;
    inner << QPointF(c.x(), c.y() - top)
          << QPointF(c.x() + facet, c.y())
          << QPointF(c.x(), c.y() + bottom);
    p.setBrush(QColor(255, 255, 255, int(40 + 50 * pulse)));
    p.setPen(Qt::NoPen);
    p.drawPolygon(inner);

    // Nucleo brillante
    QRadialGradient core(c, r * 0.7);
    core.setColorAt(0.0, QColor(255, 255, 255, int(200 + 55 * pulse)));
    core.setColorAt(1.0, QColor(120, 255, 240, 0));
    p.setBrush(core);
    p.drawEllipse(c, r * 0.7, r * 0.7);
}

void NexusBanner::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent(event);  // fondo y borde definidos por la hoja de estilos

    const double t = clock.isValid() ? clock.elapsed() / 1000.0 : 0.0;
    const QRectF area = QRectF(rect()).adjusted(1, 1, -1, -1);
    if (area.width() < 10 || area.height() < 10) {
        return;
    }

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPainterPath clip;
    clip.addRoundedRect(area, 5, 5);
    p.setClipPath(clip);

    // Barrido de luz Hextech que cruza el panel
    const double sweepW = area.width() * 0.35;
    const double sweepX = area.left() - sweepW + std::fmod(t * 140.0, area.width() + sweepW * 2.0);
    QLinearGradient sweep(sweepX, 0, sweepX + sweepW, 0);
    sweep.setColorAt(0.0, QColor(10, 200, 185, 0));
    sweep.setColorAt(0.5, QColor(10, 200, 185, 34));
    sweep.setColorAt(1.0, QColor(10, 200, 185, 0));
    p.fillRect(area, sweep);

    // Particulas
    p.setPen(Qt::NoPen);
    for (const Mote &m : motes) {
        const double tw = 0.5 + 0.5 * qSin(t * 2.4 + m.phase);
        QColor col = m.gold ? kGoldBright : QColor(120, 255, 240);
        col.setAlpha(int(40 + 150 * tw));
        const QPointF pos(area.left() + m.x * area.width(), area.top() + m.y * area.height());
        p.setBrush(col);
        p.drawEllipse(pos, m.size, m.size);
    }

    // Cristal Nexus, entre el titulo y el boton de la derecha
    const double radius = qMin(area.height() * 0.24, 22.0);
    const QPointF crystalCenter(area.left() + area.width() * 0.62, area.center().y());
    drawNexusCrystal(p, crystalCenter, radius, t);

    // Linea dorada animada en el borde inferior
    const double lineW = area.width() * 0.28;
    const double lineX = area.left() - lineW + std::fmod(t * 220.0, area.width() + lineW * 2.0);
    QLinearGradient edge(lineX, 0, lineX + lineW, 0);
    edge.setColorAt(0.0, QColor(240, 214, 140, 0));
    edge.setColorAt(0.5, QColor(255, 236, 170, 230));
    edge.setColorAt(1.0, QColor(240, 214, 140, 0));
    p.fillRect(QRectF(area.left(), area.bottom() - 2.0, area.width(), 2.0), edge);

    // Linea superior sutil en cian
    const double topX = area.right() - std::fmod(t * 160.0, area.width() + lineW * 2.0);
    QLinearGradient topEdge(topX, 0, topX + lineW, 0);
    topEdge.setColorAt(0.0, QColor(10, 200, 185, 0));
    topEdge.setColorAt(0.5, QColor(90, 255, 240, 170));
    topEdge.setColorAt(1.0, QColor(10, 200, 185, 0));
    p.fillRect(QRectF(area.left(), area.top(), area.width(), 1.5), topEdge);
}
