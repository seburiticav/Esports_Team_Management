#ifndef NEXUSBANNER_H
#define NEXUSBANNER_H

#include <QElapsedTimer>
#include <QFrame>
#include <QTimer>
#include <QVector>

// Panel superior "Nexus" con animacion puramente visual (estilo cliente de LoL):
// cristal Nexus que gira y pulsa, particulas Hextech y brillo dorado en el borde.
// No interactua con la logica ni con las estructuras de datos de la aplicacion.
class NexusBanner : public QFrame
{
    Q_OBJECT

public:
    explicit NexusBanner(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    struct Mote {
        double x;      // 0..1 (relativo al ancho)
        double y;      // 0..1 (relativo al alto)
        double speed;  // fraccion del alto por segundo
        double size;
        double phase;
        bool gold;
    };

    void drawNexusCrystal(QPainter &p, const QPointF &center, double radius, double t) const;

    QTimer frameTimer;
    QElapsedTimer clock;
    qint64 lastTickMs = 0;
    QVector<Mote> motes;
};

#endif // NEXUSBANNER_H
