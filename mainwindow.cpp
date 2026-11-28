#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDateEdit>
#include <QCompleter>
#include <QDebug>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QFontMetrics>
#include <QHeaderView>
#include <QAction>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QHash>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPixmap>
#include <QPolygon>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QTabBar>
#include <QTableWidgetItem>
#include <QTimer>
#include <QStringListModel>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
QString findCsvDirectory()
{
    const QStringList startingPoints = {
        QDir::currentPath(),
        QCoreApplication::applicationDirPath()
    };

    for (const QString& startingPoint : startingPoints) {
        QDir directory(startingPoint);
        while (directory.exists()) {
            if (directory.exists("CSVs")) return directory.filePath("CSVs");
            const QString currentPath = directory.absolutePath();
            if (!directory.cdUp() || directory.absolutePath() == currentPath) break;
        }
    }

    return QDir::current().filePath("CSVs");
}

bool createEmptyLolUsersCsv(const QString& filePath, QString* errorMessage)
{
    if (QFile::exists(filePath)) return true;

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (errorMessage) *errorMessage = file.errorString();
        return false;
    }

    const QByteArray header =
        "user_id,player_id_number,riot_id,tagline,puuid,soloq_rank,winrate\n";
    if (file.write(header) != header.size()) {
        if (errorMessage) *errorMessage = file.errorString();
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (errorMessage) *errorMessage = file.errorString();
        return false;
    }
    return true;
}

const QStringList& scrimCsvHeaders()
{
    static const QStringList headers = {
        "scrim_id", "played_at", "opponent", "patch", "result",
        "our_score", "opponent_score", "notes", "top_player_id",
        "jungle_player_id", "mid_player_id", "adc_player_id",
        "support_player_id"
    };
    return headers;
}

const QStringList& scrimDraftCsvHeaders()
{
    static const QStringList headers = {
        "scrim_id", "action_order", "side", "action_type",
        "champion_id", "champion_name"
    };
    return headers;
}

const QStringList& globalChampionStatsCsvHeaders()
{
    static const QStringList headers = {
        "region", "patch", "champion_name", "winrate", "games"
    };
    return headers;
}

struct KdaTotals {
    qint64 kills = 0;
    qint64 deaths = 0;
    qint64 assists = 0;
    qint64 wins = 0;
    qint64 games = 0;
};

struct AddKdaTotals {
    KdaTotals operator()(const KdaTotals& left, const KdaTotals& right) const
    {
        return {
            left.kills + right.kills,
            left.deaths + right.deaths,
            left.assists + right.assists,
            left.wins + right.wins,
            left.games + right.games
        };
    }
};

QString riotReplyError(QNetworkReply* reply, const QByteArray& body)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error == QJsonParseError::NoError && document.isObject()) {
        const QString message = document.object().value("status").toObject()
                                    .value("message").toString();
        if (!message.isEmpty()) {
            return QString("Riot API: %1").arg(message);
        }
    }

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 0) {
        return QString("Riot API respondió con HTTP %1.").arg(status);
    }
    return reply->errorString();
}

QIcon countryFlagIcon(const QString& country)
{
    static const QHash<QString, QString> countryCodes = {
        {"argentina", "AR"}, {"bolivia", "BO"}, {"brasil", "BR"},
        {"brazil", "BR"}, {"chile", "CL"}, {"colombia", "CO"},
        {"costa rica", "CR"}, {"cuba", "CU"}, {"ecuador", "EC"},
        {"el salvador", "SV"}, {"guatemala", "GT"}, {"haití", "HT"},
        {"haiti", "HT"}, {"honduras", "HN"}, {"jamaica", "JM"},
        {"méxico", "MX"}, {"mexico", "MX"}, {"nicaragua", "NI"},
        {"panamá", "PA"}, {"panama", "PA"}, {"paraguay", "PY"},
        {"perú", "PE"}, {"peru", "PE"}, {"puerto rico", "PR"},
        {"república dominicana", "DO"}, {"republica dominicana", "DO"},
        {"uruguay", "UY"}, {"venezuela", "VE"}
    };

    const QString code = countryCodes.value(country.trimmed().toLower());
    if (code.isEmpty()) return {};

    const QColor blue("#75aadb");
    const QColor darkBlue("#0038a8");
    const QColor red("#d52b1e");
    const QColor yellow("#fcd116");
    const QColor green("#009739");
    const QColor white(Qt::white);
    QPixmap flag(36, 24);
    flag.fill(white);
    QPainter painter(&flag);
    painter.setRenderHint(QPainter::Antialiasing);

    const auto horizontal = [&](const QColor& first, const QColor& second,
                                const QColor& third) {
        painter.fillRect(0, 0, 36, 8, first);
        painter.fillRect(0, 8, 36, 8, second);
        painter.fillRect(0, 16, 36, 8, third);
    };
    const auto vertical = [&](const QColor& first, const QColor& second,
                              const QColor& third) {
        painter.fillRect(0, 0, 12, 24, first);
        painter.fillRect(12, 0, 12, 24, second);
        painter.fillRect(24, 0, 12, 24, third);
    };

    if (code == "AR") {
        horizontal(blue, white, blue);
        painter.setBrush(yellow);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPoint(18, 12), 2, 2);
    } else if (code == "BO") {
        horizontal(red, yellow, green);
    } else if (code == "BR") {
        painter.fillRect(flag.rect(), QColor("#009b3a"));
        painter.setBrush(yellow);
        painter.setPen(Qt::NoPen);
        painter.drawPolygon(QPolygon({{18, 3}, {33, 12}, {18, 21}, {3, 12}}));
        painter.setBrush(QColor("#002776"));
        painter.drawEllipse(QPoint(18, 12), 5, 5);
    } else if (code == "CL") {
        painter.fillRect(0, 12, 36, 12, red);
        painter.fillRect(0, 0, 12, 12, darkBlue);
        painter.fillRect(12, 0, 24, 12, white);
        painter.setBrush(white);
        painter.drawEllipse(QPoint(6, 6), 2, 2);
    } else if (code == "CO") {
        painter.fillRect(0, 0, 36, 12, yellow);
        painter.fillRect(0, 12, 36, 6, darkBlue);
        painter.fillRect(0, 18, 36, 6, red);
    } else if (code == "CR") {
        painter.fillRect(0, 0, 36, 4, darkBlue);
        painter.fillRect(0, 4, 36, 4, white);
        painter.fillRect(0, 8, 36, 8, red);
        painter.fillRect(0, 16, 36, 4, white);
        painter.fillRect(0, 20, 36, 4, darkBlue);
    } else if (code == "CU") {
        painter.fillRect(0, 0, 36, 5, darkBlue);
        painter.fillRect(0, 10, 36, 4, darkBlue);
        painter.fillRect(0, 19, 36, 5, darkBlue);
        painter.setBrush(red);
        painter.setPen(Qt::NoPen);
        painter.drawPolygon(QPolygon({{0, 0}, {15, 12}, {0, 24}}));
        painter.setBrush(white);
        painter.drawEllipse(QPoint(5, 12), 1, 1);
    } else if (code == "DO") {
        painter.fillRect(0, 0, 16, 10, darkBlue);
        painter.fillRect(20, 0, 16, 10, red);
        painter.fillRect(0, 14, 16, 10, red);
        painter.fillRect(20, 14, 16, 10, darkBlue);
        painter.fillRect(16, 0, 4, 24, white);
        painter.fillRect(0, 10, 36, 4, white);
    } else if (code == "EC") {
        painter.fillRect(0, 0, 36, 12, yellow);
        painter.fillRect(0, 12, 36, 6, darkBlue);
        painter.fillRect(0, 18, 36, 6, red);
    } else if (code == "GT") {
        vertical(blue, white, blue);
    } else if (code == "HN" || code == "NI" || code == "SV") {
        horizontal(darkBlue, white, darkBlue);
        painter.setBrush(code == "HN" ? darkBlue : blue);
        painter.setPen(Qt::NoPen);
        if (code == "HN") {
            painter.drawEllipse(QPoint(15, 10), 1, 1);
            painter.drawEllipse(QPoint(21, 10), 1, 1);
            painter.drawEllipse(QPoint(18, 12), 1, 1);
            painter.drawEllipse(QPoint(15, 14), 1, 1);
            painter.drawEllipse(QPoint(21, 14), 1, 1);
        } else {
            painter.drawEllipse(QPoint(18, 12), 2, 2);
        }
    } else if (code == "HT") {
        horizontal(darkBlue, red, white);
    } else if (code == "JM") {
        painter.fillRect(flag.rect(), QColor("#009b3a"));
        painter.setPen(QPen(yellow, 5));
        painter.drawLine(0, 0, 36, 24);
        painter.drawLine(0, 24, 36, 0);
        painter.fillRect(0, 0, 12, 8, QColor("#009b3a"));
        painter.fillRect(24, 16, 12, 8, QColor("#009b3a"));
        painter.fillRect(24, 0, 12, 8, Qt::black);
        painter.fillRect(0, 16, 12, 8, Qt::black);
    } else if (code == "MX") {
        vertical(green, white, red);
        painter.setBrush(QColor("#8c5a2b"));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPoint(18, 12), 2, 3);
    } else if (code == "PA") {
        painter.fillRect(0, 0, 18, 12, white);
        painter.fillRect(18, 0, 18, 12, red);
        painter.fillRect(0, 12, 18, 12, darkBlue);
        painter.fillRect(18, 12, 18, 12, white);
        painter.setBrush(darkBlue);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPoint(9, 6), 2, 2);
        painter.setBrush(red);
        painter.drawEllipse(QPoint(27, 18), 2, 2);
    } else if (code == "PE") {
        vertical(red, white, red);
    } else if (code == "PR") {
        painter.fillRect(0, 0, 36, 5, red);
        painter.fillRect(0, 10, 36, 4, red);
        painter.fillRect(0, 19, 36, 5, red);
        painter.setBrush(darkBlue);
        painter.setPen(Qt::NoPen);
        painter.drawPolygon(QPolygon({{0, 0}, {18, 12}, {0, 24}}));
        painter.setBrush(white);
        painter.drawEllipse(QPoint(6, 12), 2, 2);
    } else if (code == "PY") {
        horizontal(red, white, darkBlue);
    } else if (code == "UY") {
        painter.fillRect(flag.rect(), white);
        for (int y = 5; y < 24; y += 5) painter.fillRect(0, y, 36, 2, blue);
        painter.fillRect(0, 0, 14, 11, white);
        painter.setBrush(yellow);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPoint(7, 5), 3, 3);
    } else if (code == "VE") {
        horizontal(yellow, darkBlue, red);
        painter.setPen(QPen(white, 1));
        for (int i = 0; i < 7; ++i) {
            const qreal x = 7.0 + i * 3.7;
            const qreal y = 9.0 - qAbs(3 - i) * 0.8;
            painter.drawEllipse(QPointF(x, y), 0.7, 0.7);
        }
    } else {
        return {};
    }

    painter.end();
    QIcon icon(flag);
    return icon;
}

QIcon rankedEmblemIcon(const QString& rank)
{
    const QString tier = rank.section(QLatin1Char(' '), 0, 0).trimmed().toUpper();
    static const QHash<QString, QString> emblemNames = {
        {"UNRANKED", "Emblem_Unranked.png"},
        {"IRON", "Emblem_Iron.png"},
        {"BRONZE", "Emblem_Bronze.png"},
        {"SILVER", "Emblem_Silver.png"},
        {"GOLD", "Emblem_Gold.png"},
        {"PLATINUM", "Emblem_Platinum.png"},
        {"EMERALD", "Emblem_Emerald.png"},
        {"DIAMOND", "Emblem_Diamond.png"},
        {"MASTER", "Emblem_Master.png"},
        {"GRANDMASTER", "Emblem_Grandmaster.png"},
        {"CHALLENGER", "Emblem_Challenger.png"}
    };

    const QString fileName = emblemNames.value(tier);
    if (fileName.isEmpty()) return {};

    const QStringList startingPoints = {
        QDir::currentPath(),
        QCoreApplication::applicationDirPath()
    };
    for (const QString& startingPoint : startingPoints) {
        QDir directory(startingPoint);
        while (directory.exists()) {
            const QString imagePath =
                directory.filePath(QStringLiteral("assets/ranked_emblems/") + fileName);
            if (QFile::exists(imagePath)) return QIcon(imagePath);

            const QString currentPath = directory.absolutePath();
            if (!directory.cdUp() || directory.absolutePath() == currentPath) break;
        }
    }

    return {};
}

QIcon teamLogoIcon(const QString& teamName)
{
    QString fileName = teamName;
    fileName.replace(' ', '_');
    fileName.replace(QStringLiteral("Leviatán"), QStringLiteral("Leviatan"));
    const QString logoPath = QDir(findCsvDirectory()).filePath(
        QStringLiteral("../assets/team_logos/") + fileName + QStringLiteral(".png"));
    return QFile::exists(logoPath) ? QIcon(logoPath) : QIcon();
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    QFile themeFile(QStringLiteral(":/styles/client_theme.qss"));
    if (themeFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(themeFile.readAll()));
    } else {
        qWarning() << "No se pudo cargar el tema visual:" << themeFile.errorString();
    }
    ui->dataTabs->setUsesScrollButtons(true);
    playerSearchModel = new QStringListModel(this);
    playerSearchCompleter = new QCompleter(playerSearchModel, this);
    playerSearchCompleter->setCaseSensitivity(Qt::CaseInsensitive);
    playerSearchCompleter->setCompletionMode(QCompleter::PopupCompletion);
    playerSearchCompleter->setFilterMode(Qt::MatchStartsWith);
    ui->searchPlayerEdit->setCompleter(playerSearchCompleter);
    riotApiKey = qgetenv("RIOT_API_KEY").trimmed();
    QMenu* riotMenu = menuBar()->addMenu("Riot API");
    QAction* configureApiKeyAction =
        riotMenu->addAction("Configurar o cambiar API key...");
    QAction* clearApiKeyAction = riotMenu->addAction("Borrar API key de esta sesión");
    connect(configureApiKeyAction, &QAction::triggered,
            this, &MainWindow::configureRiotApiKey);
    connect(clearApiKeyAction, &QAction::triggered,
            this, &MainWindow::clearRiotApiKey);
    downloadDataButton = ui->downloadDataButton;
    connect(downloadDataButton, &QPushButton::clicked,
            this, &MainWindow::downloadRiotStatistics);
    connect(ui->searchPlayerEdit, &QLineEdit::textChanged, this,
            [this](const QString& text) {
                const QString query = text.trimmed();
                if (!query.isEmpty()) {
            const int* exactMatch =
                playerIndicesById.find(query.toStdString());
            if (exactMatch) {
                for (int row = 0; row < ui->tablePlayers->rowCount(); ++row) {
                    ui->tablePlayers->setRowHidden(row, row != *exactMatch);
                }
                return;
            }
                }
                for (int row = 0; row < ui->tablePlayers->rowCount(); ++row){
            bool matches = false;
                    for (int column = 0; column < ui->tablePlayers->columnCount(); ++column){
                const QTableWidgetItem* item = ui->tablePlayers ->item(row,column);
                        if (item && item->text().contains(text, Qt::CaseInsensitive)) {
                    matches = true;
                            break;
                        }
                    }
                    ui->tablePlayers->setRowHidden(row, !matches);
                }
    });
    connect(ui->searchPlayerEdit, &QLineEdit::textEdited, this,
            [this](const QString& text) {
                const std::string prefix =
                    text.trimmed().toCaseFolded().toUtf8().toStdString();
                QStringList suggestions;
                for (const std::string& value : playerNameTrie.complete(prefix, 12)) {
                    suggestions.append(QString::fromUtf8(value.c_str()));
                }
                playerSearchModel->setStringList(suggestions);
                playerSearchCompleter->setCompletionPrefix(text);
                if (suggestions.isEmpty() || text.trimmed().isEmpty()) {
                    playerSearchCompleter->popup()->hide();
                } else if (playerSearchCompleter->completionCount() > 0) {
                    playerSearchCompleter->complete();
                }
            });
    ui->tablePlayers->setColumnCount(6);
    ui->tablePlayers->setHorizontalHeaderLabels(
        {"ID", "Nombre", "Apellido", "País", "Fecha de nacimiento", "Rol"});
    ui->tablePlayers->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tablePlayers->verticalHeader()->setVisible(false);
    ui->tableLolUsers->setColumnCount(7);
    ui->tableLolUsers->setHorizontalHeaderLabels(
        {"ID cuenta", "Jugador", "Riot ID", "Tagline", "PUUID", "Rango", "Winrate"});
    ui->tableLolUsers->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    ui->tableLolUsers->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    ui->tableLolUsers->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui->tableLolUsers->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    ui->tableLolUsers->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    ui->tableLolUsers->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    ui->tableLolUsers->setColumnWidth(3, 100);
    ui->tableLolUsers->setColumnWidth(5, 170);
    ui->tableLolUsers->setColumnWidth(6, 105);
    ui->tableLolUsers->setColumnHidden(0, true);
    ui->tableLolUsers->setColumnHidden(4, true);
    ui->tableLolUsers->verticalHeader()->setVisible(false);
    ui->tableLolUsers->verticalHeader()->setDefaultSectionSize(46);
    ui->tableLolUsers->setShowGrid(false);
    ui->tableLolUsers->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(ui->addLolAccountButton, &QPushButton::clicked,
            this, &MainWindow::addLolAccount);
    connect(ui->updateLolAccountButton, &QPushButton::clicked,
            this, &MainWindow::updateSelectedLolAccount);
    connect(ui->updateAllLolAccountsButton, &QPushButton::clicked,
            this, &MainWindow::updateAllLolAccounts);
    connect(ui->addPlayerButton, &QPushButton::clicked, this, &MainWindow::addPlayer);
    connect(ui->editPlayerButton, &QPushButton::clicked, this, &MainWindow::editPlayer);
    connect(ui->removePlayerButton, &QPushButton::clicked, this, &MainWindow::removePlayer);
    connect(ui->changePlayerRoleButton, &QPushButton::clicked,
            this, &MainWindow::changeSelectedPlayerRole);
    connect(ui->undoPlayerRoleButton, &QPushButton::clicked,
            this, &MainWindow::undoLastRoleChange);
    connect(ui->tablePlayers, &QTableWidget::itemSelectionChanged, this,[this](){
    const int row = ui->tablePlayers->currentRow();
    if (row < 0) return;

    const QTableWidgetItem* nameitem = ui->tablePlayers->item(row, 1);
    if (nameitem){
        ui->statusbar->showMessage(
            QString("Jugador Seleccionado: %1").arg(nameitem->text()));
    }
    });

    playersCsvPath = QDir(findCsvDirectory()).filePath("state_players.csv");
    QString error;
    if (!core.loadPlayers(playersCsvPath, &error)) {
        ui->statusbar->showMessage(
            QString("No se pudieron cargar los jugadores desde %1: %2")
                .arg(playersCsvPath, error));
    } else {
        ui->statusbar->showMessage(
            QString("%1 jugadores cargados desde CSV.").arg(core.getPlayers().size()));
    }

    refreshPlayersTable();

    lolUsersCsvPath = QDir(findCsvDirectory()).filePath("state_lol_users.csv");
    QString lolUsersError;
    if (!createEmptyLolUsersCsv(lolUsersCsvPath, &lolUsersError)) {
        ui->lolUsersStatusLabel->setText(
            QString("No se pudo preparar el archivo de cuentas: %1").arg(lolUsersError));
        return;
    }
    if (!core.loadLolUsers(lolUsersCsvPath, &lolUsersError)) {
        ui->lolUsersStatusLabel->setText(
            QString("No se pudieron cargar las cuentas: %1").arg(lolUsersError));
        return;
    }

    refreshLolUsersTable();
    refreshSummaryReports();
    const auto& lolUsers = core.getLolUsers();
    ui->lolUsersStatusLabel->setText(
        lolUsers.isEmpty()
            ? QStringLiteral("Aún no hay cuentas.")
            : QString("%1 cuentas cargadas desde CSV.").arg(lolUsers.size()));

    addCsvDataTabs();
    QString undoStackError;
    if (!rebuildRoleUndoStack(&undoStackError)) {
        QMessageBox::warning(this, "Auditoría de roles inválida", undoStackError);
    }
    addSummaryReportTabs();
    addScrimsTab();
    configureSectionNavigation();
}

void MainWindow::configureSectionNavigation()
{
    auto* mainLayout = qobject_cast<QVBoxLayout*>(ui->centralwidget->layout());
    if (!mainLayout) {
        qWarning() << "No se pudo configurar la navegación: falta el layout principal.";
        return;
    }

    mainLayout->removeWidget(ui->dataTabs);
    auto* workspaceLayout = new QHBoxLayout;
    workspaceLayout->setContentsMargins(0, 0, 0, 0);
    workspaceLayout->setSpacing(14);

    auto* navigationPanel = new QFrame(ui->centralwidget);
    navigationPanel->setObjectName(QStringLiteral("navigationPanel"));
    navigationPanel->setFixedWidth(228);
    auto* navigationLayout = new QVBoxLayout(navigationPanel);
    navigationLayout->setContentsMargins(12, 18, 12, 12);
    navigationLayout->setSpacing(8);

    auto* navigationEyebrow = new QLabel(QStringLiteral("COMMAND CENTER"),
                                         navigationPanel);
    navigationEyebrow->setObjectName(QStringLiteral("navigationEyebrow"));
    navigationLayout->addWidget(navigationEyebrow);

    auto* navigationTitle = new QLabel(QStringLiteral("OPERACIONES"),
                                       navigationPanel);
    navigationTitle->setObjectName(QStringLiteral("navigationTitle"));
    navigationLayout->addWidget(navigationTitle);

    auto* navigation = new QListWidget(navigationPanel);
    navigation->setObjectName(QStringLiteral("sectionNavigation"));
    navigation->setFrameShape(QFrame::NoFrame);
    navigation->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navigation->setSelectionMode(QAbstractItemView::SingleSelection);
    navigation->setSpacing(3);
    navigationLayout->addWidget(navigation, 1);

    auto* navigationFooter = new QLabel(
        QStringLiteral("LEAGUE OF LEGENDS\nESPORTS MANAGEMENT"), navigationPanel);
    navigationFooter->setObjectName(QStringLiteral("navigationFooter"));
    navigationFooter->setWordWrap(true);
    navigationLayout->addWidget(navigationFooter);

    auto* contentPanel = new QFrame(ui->centralwidget);
    contentPanel->setObjectName(QStringLiteral("contentPanel"));
    auto* contentLayout = new QVBoxLayout(contentPanel);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    auto* sectionHeader = new QFrame(contentPanel);
    sectionHeader->setObjectName(QStringLiteral("sectionHeader"));
    auto* sectionHeaderLayout = new QVBoxLayout(sectionHeader);
    sectionHeaderLayout->setContentsMargins(22, 17, 22, 15);
    sectionHeaderLayout->setSpacing(4);

    auto* sectionEyebrow = new QLabel(QStringLiteral("TEAM OVERVIEW"),
                                      sectionHeader);
    sectionEyebrow->setObjectName(QStringLiteral("sectionEyebrow"));
    sectionHeaderLayout->addWidget(sectionEyebrow);

    auto* sectionTitle = new QLabel(sectionHeader);
    sectionTitle->setObjectName(QStringLiteral("sectionTitle"));
    sectionHeaderLayout->addWidget(sectionTitle);

    auto* sectionDescription = new QLabel(sectionHeader);
    sectionDescription->setObjectName(QStringLiteral("sectionDescription"));
    sectionHeaderLayout->addWidget(sectionDescription);

    contentLayout->addWidget(sectionHeader);
    contentLayout->addWidget(ui->dataTabs, 1);
    workspaceLayout->addWidget(navigationPanel);
    workspaceLayout->addWidget(contentPanel, 1);
    mainLayout->addLayout(workspaceLayout, 1);

    if (QTabBar* tabBar = ui->dataTabs->findChild<QTabBar*>()) {
        tabBar->hide();
    } else {
        qWarning() << "No se pudo ocultar la barra de pestañas.";
    }

    const auto groupForTitle = [](const QString& title) {
        if (title == QStringLiteral("Jugadores")
            || title == QStringLiteral("Cuentas de LoL")
            || title == QStringLiteral("Equipos")
            || title == QStringLiteral("Contratos")) {
            return QStringLiteral("GESTIÓN DEL EQUIPO");
        }
        if (title == QStringLiteral("Maestrías")
            || title == QStringLiteral("Estadísticas")) {
            return QStringLiteral("DATOS DE LEAGUE");
        }
        if (title == QStringLiteral("Cambios de rol")) {
            return QStringLiteral("ACTIVIDAD");
        }
        return QStringLiteral("INFORMES");
    };

    QString previousGroup;
    for (int index = 0; index < ui->dataTabs->count(); ++index) {
        const QString title = ui->dataTabs->tabText(index);
        const QString group = groupForTitle(title);
        if (group != previousGroup) {
            auto* heading = new QListWidgetItem(group, navigation);
            heading->setFlags(Qt::NoItemFlags);
            heading->setData(Qt::UserRole, -1);
            QFont headingFont = navigation->font();
            headingFont.setPointSize(8);
            headingFont.setBold(true);
            heading->setFont(headingFont);
            heading->setForeground(QColor(QStringLiteral("#718293")));
            heading->setSizeHint(QSize(0, 34));
            previousGroup = group;
        }

        auto* item = new QListWidgetItem(title, navigation);
        item->setData(Qt::UserRole, index);
        item->setSizeHint(QSize(0, 40));
    }

    const QHash<QString, QString> descriptions = {
        {QStringLiteral("Jugadores"), QStringLiteral("GESTIÓN DE ROSTER Y ROLES")},
        {QStringLiteral("Cuentas de LoL"), QStringLiteral("CUENTAS Y RANGOS DE RIOT")},
        {QStringLiteral("Equipos"), QStringLiteral("ORGANIZACIONES Y LIGAS")},
        {QStringLiteral("Contratos"), QStringLiteral("PLANTILLA Y VIGENCIA")},
        {QStringLiteral("Maestrías"), QStringLiteral("DOMINIO DE CAMPEONES")},
        {QStringLiteral("Estadísticas"), QStringLiteral("RENDIMIENTO EN PARTIDAS")},
        {QStringLiteral("Cambios de rol"), QStringLiteral("HISTORIAL DE CAMBIOS")},
        {QStringLiteral("Jugadores registrados"), QStringLiteral("VISTA GENERAL DEL ROSTER")},
        {QStringLiteral("Bajo rendimiento"), QStringLiteral("SEGUIMIENTO DE RENDIMIENTO")},
        {QStringLiteral("Agentes libres"), QStringLiteral("JUGADORES SIN CONTRATO ACTIVO")},
        {QStringLiteral("Últimas cinco partidas"),
         QStringLiteral("PARTIDAS RECIENTES DE LA CUENTA")},
        {QStringLiteral("Winrate por parche"),
         QStringLiteral("VICTORIAS POR CAMPEÓN Y VERSIÓN DEL JUEGO")}
    };

    connect(navigation, &QListWidget::currentRowChanged, this,
            [this, navigation](int row) {
                if (row < 0) return;
                const QListWidgetItem* item = navigation->item(row);
                if (!item) return;
                const int pageIndex = item->data(Qt::UserRole).toInt();
                if (pageIndex >= 0) ui->dataTabs->setCurrentIndex(pageIndex);
            });

    const auto updateSection = [this, navigation, sectionTitle,
                                sectionDescription, descriptions](int index) {
        if (index < 0 || index >= ui->dataTabs->count()) return;
        const QString title = ui->dataTabs->tabText(index);
        sectionTitle->setText(title);
        sectionDescription->setText(
            descriptions.value(title, QStringLiteral("DATOS DEL EQUIPO")));
        for (int row = 0; row < navigation->count(); ++row) {
            if (navigation->item(row)->data(Qt::UserRole).toInt() == index) {
                navigation->setCurrentRow(row);
                break;
            }
        }
    };
    connect(ui->dataTabs, &QTabWidget::currentChanged, this, updateSection);
    updateSection(ui->dataTabs->currentIndex());
}

void MainWindow::updateSelectedLolAccount()
{
    const int index = ui->tableLolUsers->currentRow();
    if (index < 0 || index >= core.getLolUsers().size()) {
        QMessageBox::information(this, "Selecciona una cuenta",
                                 "Selecciona la cuenta de LoL que quieres actualizar.");
        return;
    }

    if (!ensureRiotApiKey()) return;

    lolAccountUpdateQueue.clear();
    lolAccountUpdateQueue.enqueue(index);
    lolAccountUpdateTotal = 1;
    lolAccountUpdateSuccesses = 0;
    lolAccountUpdateErrors.clear();
    updatingAllLolAccounts = false;
    ui->updateLolAccountButton->setEnabled(false);
    ui->updateAllLolAccountsButton->setEnabled(false);
    ui->tableLolUsers->setEnabled(false);
    processNextLolAccountUpdate();
}

void MainWindow::updateAllLolAccounts()
{
    if (core.getLolUsers().isEmpty()) {
        QMessageBox::information(this, "No hay cuentas",
                                 "No hay cuentas de LoL para actualizar.");
        return;
    }

    if (!ensureRiotApiKey()) return;

    if (QMessageBox::question(
            this, "Actualizar todas las cuentas",
            QString("Se consultarán %1 cuentas de Riot. Esto puede tardar un poco. ¿Continuar?")
                .arg(core.getLolUsers().size()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    lolAccountUpdateQueue.clear();
    for (int index = 0; index < core.getLolUsers().size(); ++index) {
        lolAccountUpdateQueue.enqueue(index);
    }
    lolAccountUpdateTotal = lolAccountUpdateQueue.size();
    lolAccountUpdateSuccesses = 0;
    lolAccountUpdateErrors.clear();
    updatingAllLolAccounts = true;
    ui->updateLolAccountButton->setEnabled(false);
    ui->updateAllLolAccountsButton->setEnabled(false);
    ui->tableLolUsers->setEnabled(false);
    processNextLolAccountUpdate();
}

void MainWindow::configureRiotApiKey()
{
    bool accepted = false;
    const QString key = QInputDialog::getText(
        this, "Configurar API key de Riot",
        "Pega tu API key. Se mantendrá solo en memoria mientras el programa esté abierto:",
        QLineEdit::Password, QString{}, &accepted).trimmed();
    if (!accepted) return;
    if (key.isEmpty()) {
        QMessageBox::warning(this, "API key vacía",
                             "No se cambió la API key porque el campo está vacío.");
        return;
    }

    riotApiKey = key.toUtf8();
    ui->statusbar->showMessage(
        "API key de Riot actualizada para esta sesión.", 10000);
}

void MainWindow::clearRiotApiKey()
{
    if (riotApiKey.isEmpty()) {
        QMessageBox::information(this, "Sin API key",
                                 "No hay una API key configurada en esta sesión.");
        return;
    }

    if (QMessageBox::question(
            this, "Borrar API key",
            "¿Borrar la API key de Riot de la memoria de esta sesión?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }

    riotApiKey.fill('\0');
    riotApiKey.clear();
    ui->statusbar->showMessage(
        "API key de Riot borrada de esta sesión.", 10000);
}

bool MainWindow::ensureRiotApiKey()
{
    if (!riotApiKey.isEmpty()) return true;

    bool accepted = false;
    const QString key = QInputDialog::getText(
        this, "Falta la API key de Riot",
        "Pega tu API key para continuar. Solo se conservará mientras el programa esté abierto:",
        QLineEdit::Password, QString{}, &accepted).trimmed();
    if (!accepted) return false;
    if (key.isEmpty()) {
        QMessageBox::warning(this, "API key vacía",
                             "No se puede consultar Riot sin una API key.");
        return false;
    }

    riotApiKey = key.toUtf8();
    return true;
}

void MainWindow::processNextLolAccountUpdate()
{
    if (lolAccountUpdateQueue.empty()) {
        const int failed = lolAccountUpdateTotal - lolAccountUpdateSuccesses;
        ui->updateLolAccountButton->setEnabled(true);
        ui->updateAllLolAccountsButton->setEnabled(true);
        ui->tableLolUsers->setEnabled(true);

        if (failed == 0) {
            ui->lolUsersStatusLabel->setText(
                QString("%1 cuentas actualizadas desde Riot y guardadas en CSV.")
                    .arg(lolAccountUpdateSuccesses));
        } else {
            ui->lolUsersStatusLabel->setText(
                QString("%1 de %2 cuentas actualizadas. Fallos: %3")
                    .arg(lolAccountUpdateSuccesses)
                    .arg(lolAccountUpdateTotal)
                    .arg(lolAccountUpdateErrors.join("; ")));
        }
        updatingAllLolAccounts = false;
        return;
    }

    const int index = lolAccountUpdateQueue.dequeue();
    const LoLUser selectedUser = core.getLolUsers()[index];
    const QString riotId = QString::fromStdString(selectedUser.riotId).trimmed();
    const QString tagline = QString::fromStdString(selectedUser.tagline).trimmed();
    if (riotId.isEmpty() || tagline.isEmpty()) {
        finishLolAccountUpdate(index, "Riot ID o tagline vacío");
        return;
    }

    const int current = lolAccountUpdateTotal - lolAccountUpdateQueue.size();
    ui->lolUsersStatusLabel->setText(
        QString("Actualizando cuenta %1 de %2: %3#%4...")
            .arg(current).arg(lolAccountUpdateTotal).arg(riotId, tagline));

    const QString encodedRiotId = QString::fromLatin1(QUrl::toPercentEncoding(riotId));
    const QString encodedTagline = QString::fromLatin1(QUrl::toPercentEncoding(tagline));
    const QUrl accountUrl(QStringLiteral(
        "https://americas.api.riotgames.com/riot/account/v1/accounts/by-riot-id/%1/%2")
                              .arg(encodedRiotId, encodedTagline));
    QNetworkRequest accountRequest(accountUrl);
    accountRequest.setRawHeader("X-Riot-Token", riotApiKey);
    QNetworkReply* accountReply = networkManager.get(accountRequest);
    connect(accountReply, &QNetworkReply::finished, this,
            [this, accountReply, index, selectedUser]() {
        const QByteArray body = accountReply->readAll();
        if (accountReply->error() != QNetworkReply::NoError) {
            const QString error = riotReplyError(accountReply, body);
            accountReply->deleteLater();
            finishLolAccountUpdate(index, error);
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        const QString puuid = document.object().value("puuid").toString();
        accountReply->deleteLater();
        if (parseError.error != QJsonParseError::NoError || puuid.isEmpty()) {
            finishLolAccountUpdate(index, "Riot no devolvió un PUUID válido");
            return;
        }

        const QString encodedPuuid = QString::fromLatin1(QUrl::toPercentEncoding(puuid));
        const QUrl rankUrl(QStringLiteral(
            "https://la1.api.riotgames.com/lol/league/v4/entries/by-puuid/%1")
                               .arg(encodedPuuid));
        QNetworkRequest rankRequest(rankUrl);
        rankRequest.setRawHeader("X-Riot-Token", riotApiKey);
        QNetworkReply* rankReply = networkManager.get(rankRequest);
        connect(rankReply, &QNetworkReply::finished, this,
                [this, rankReply, index, selectedUser, puuid]() {
            const QByteArray rankBody = rankReply->readAll();
            if (rankReply->error() != QNetworkReply::NoError) {
                const QString error = riotReplyError(rankReply, rankBody);
                rankReply->deleteLater();
                finishLolAccountUpdate(index, error);
                return;
            }

            QJsonParseError rankParseError;
            const QJsonDocument rankDocument =
                QJsonDocument::fromJson(rankBody, &rankParseError);
            if (rankParseError.error != QJsonParseError::NoError
                || !rankDocument.isArray()) {
                rankReply->deleteLater();
                finishLolAccountUpdate(index, "Riot devolvió un formato de rango inesperado");
                return;
            }

            LoLUser updatedUser = selectedUser;
            updatedUser.puuid = puuid.toStdString();
            updatedUser.soloqRank = "Unranked";
            updatedUser.winrate = 0.0;
            for (const QJsonValue& value : rankDocument.array()) {
                const QJsonObject queue = value.toObject();
                if (queue.value("queueType").toString() != "RANKED_SOLO_5x5") continue;

                const QString tier = queue.value("tier").toString();
                const QString division = queue.value("rank").toString();
                const int leaguePoints = queue.value("leaguePoints").toInt();
                updatedUser.soloqRank =
                    QString("%1 %2 (%3 LP)").arg(tier, division).arg(leaguePoints).toStdString();
                const int wins = queue.value("wins").toInt();
                const int losses = queue.value("losses").toInt();
                if (wins + losses > 0) {
                    updatedUser.winrate = 100.0 * wins / (wins + losses);
                }
                break;
            }
            rankReply->deleteLater();

            QString error;
            if (!core.updateLolUser(index, updatedUser, lolUsersCsvPath, &error)) {
                finishLolAccountUpdate(index, QString("No se pudo guardar: %1").arg(error));
                return;
            }

            ++lolAccountUpdateSuccesses;
            refreshLolUsersTable();
            refreshSummaryReports();
            finishLolAccountUpdate(index);
        });
    });
}

void MainWindow::finishLolAccountUpdate(int index, const QString& error)
{
    if (!error.isEmpty()) {
        const LoLUser& user = core.getLolUsers()[index];
        const QString riotId = QString::fromStdString(user.riotId);
        const QString tagline = QString::fromStdString(user.tagline);
        lolAccountUpdateErrors.append(
            QString("%1#%2: %3").arg(riotId, tagline, error));
    }

    if (!updatingAllLolAccounts) {
        processNextLolAccountUpdate();
        return;
    }
    QTimer::singleShot(1000, this, &MainWindow::processNextLolAccountUpdate);
}

void MainWindow::refreshLolUsersTable()
{
    const auto& lolUsers = core.getLolUsers();
    QHash<QString, QString> playerNames;
    for (const Player& player : core.getPlayers()) {
        const QString playerId = QString::fromStdString(player.idNumber);
        const QString name =
            QString("%1 %2").arg(QString::fromStdString(player.name),
                                  QString::fromStdString(player.lastName)).trimmed();
        playerNames.insert(playerId, name);
    }

    ui->tableLolUsers->setRowCount(lolUsers.size());
    for (int row = 0; row < lolUsers.size(); ++row) {
        const LoLUser& user = lolUsers[row];
        const QString playerId = QString::fromStdString(user.playerIdNumber);
        auto* accountIdItem = new QTableWidgetItem(QString::number(user.userId));
        accountIdItem->setTextAlignment(Qt::AlignCenter);
        ui->tableLolUsers->setItem(row, 0, accountIdItem);

        auto* playerItem = new QTableWidgetItem(
            playerNames.value(playerId, playerId));
        playerItem->setToolTip(QString("Cédula: %1").arg(playerId));
        ui->tableLolUsers->setItem(row, 1, playerItem);

        auto* riotIdItem =
            new QTableWidgetItem(QString::fromStdString(user.riotId));
        riotIdItem->setToolTip(
            QString("PUUID: %1").arg(QString::fromStdString(user.puuid)));
        ui->tableLolUsers->setItem(row, 2, riotIdItem);

        auto* taglineItem =
            new QTableWidgetItem(QString::fromStdString(user.tagline));
        taglineItem->setTextAlignment(Qt::AlignCenter);
        ui->tableLolUsers->setItem(row, 3, taglineItem);

        auto* puuidItem = new QTableWidgetItem(QString::fromStdString(user.puuid));
        ui->tableLolUsers->setItem(row, 4, puuidItem);

        const QString rank = QString::fromStdString(user.soloqRank);
        auto* rankItem = new QTableWidgetItem(rank);
        const QIcon emblem = rankedEmblemIcon(rank);
        if (!emblem.isNull()) rankItem->setIcon(emblem);
        rankItem->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        ui->tableLolUsers->setItem(row, 5, rankItem);

        auto* winrateItem = new QTableWidgetItem(
            QString::number(user.winrate, 'f', 2) + "%");
        winrateItem->setTextAlignment(Qt::AlignCenter);
        ui->tableLolUsers->setItem(row, 6, winrateItem);
    }
}

void MainWindow::addLolAccount()
{
    if (core.getPlayers().isEmpty()) {
        QMessageBox::information(
            this, "No hay jugadores",
            "Agrega primero un jugador antes de registrar su cuenta de Riot.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Agregar cuenta de jugador");
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    auto* playerCombo = new QComboBox(&dialog);
    for (const Player& player : core.getPlayers()) {
        const QString playerId = QString::fromStdString(player.idNumber);
        const QString playerName =
            QString("%1 %2")
                .arg(QString::fromStdString(player.name),
                     QString::fromStdString(player.lastName))
                .trimmed();
        playerCombo->addItem(QString("%1 — %2").arg(playerName, playerId), playerId);
    }

    auto* riotId = new QLineEdit(&dialog);
    riotId->setPlaceholderText("Nombre de invocador");
    auto* tagline = new QLineEdit(&dialog);
    tagline->setPlaceholderText("Ejemplo: LAN");
    form->addRow("Jugador:", playerCombo);
    form->addRow("Riot ID:", riotId);
    form->addRow("Tagline:", tagline);
    layout->addLayout(form);
    layout->addWidget(new QLabel(
        "Después de agregarla, selecciónala y pulsa «Actualizar cuenta seleccionada desde Riot» "
        "para cargar su PUUID y rango.", &dialog));

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return;

    const QString riotIdValue = riotId->text().trimmed();
    const QString taglineValue = tagline->text().trimmed();
    if (riotIdValue.isEmpty() || taglineValue.isEmpty()) {
        QMessageBox::warning(
            this, "Datos incompletos",
            "Escribe el Riot ID y el tagline para agregar la cuenta.");
        return;
    }

    int nextUserId = 1;
    for (const LoLUser& user : core.getLolUsers()) {
        if (user.userId >= nextUserId) {
            if (user.userId == std::numeric_limits<int>::max()) {
                QMessageBox::warning(
                    this, "No se pudo agregar la cuenta",
                    "No quedan IDs disponibles para registrar otra cuenta.");
                return;
            }
            nextUserId = user.userId + 1;
        }
    }

    const LoLUser user{
        nextUserId,
        playerCombo->currentData().toString().toStdString(),
        riotIdValue.toStdString(),
        taglineValue.toStdString(),
        {},
        "Unranked",
        0.0
    };
    QString error;
    if (!core.addLolUser(user, lolUsersCsvPath, &error)) {
        QMessageBox::warning(this, "No se pudo agregar la cuenta", error);
        return;
    }

    refreshLolUsersTable();
    refreshSummaryReports();
    ui->tableLolUsers->selectRow(core.getLolUsers().size() - 1);
    ui->lolUsersStatusLabel->setText(
        "Cuenta agregada y guardada. Actualízala desde Riot para obtener su PUUID y rango.");
}

void MainWindow::addPlayer()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Agregar jugador");
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    auto* idNumber = new QLineEdit(&dialog);
    auto* name = new QLineEdit(&dialog);
    auto* lastName = new QLineEdit(&dialog);
    auto* country = new QLineEdit(&dialog);
    auto* birthDate = new QDateEdit(QDate::currentDate(), &dialog);
    birthDate->setCalendarPopup(true);
    birthDate->setDisplayFormat("yyyy-MM-dd");
    form->addRow("ID:", idNumber);
    form->addRow("Nombre:", name);
    form->addRow("Apellido:", lastName);
    form->addRow("País:", country);
    form->addRow("Fecha de nacimiento:", birthDate);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) return;

    const Player player{
        idNumber->text().trimmed().toStdString(),
        name->text().trimmed().toStdString(),
        lastName->text().trimmed().toStdString(),
        country->text().trimmed().toStdString(),
        birthDate->date().toString(Qt::ISODate).toStdString(),
        {}
    };
    QString error;
    if (!core.addPlayer(player, playersCsvPath, &error)) {
        QMessageBox::warning(this, "No se pudo agregar el jugador", error);
        return;
    }

    refreshPlayersTable();
    refreshSummaryReports();
    ui->statusbar->showMessage(
        QString("%1 jugadores guardados en CSV.").arg(core.getPlayers().size()));
}

void MainWindow::editPlayer()
{
    const int index = ui->tablePlayers->currentRow();
    if (index < 0 || index >= core.getPlayers().size()) {
        QMessageBox::information(this, "Selecciona un jugador",
                                 "Selecciona la fila del jugador que quieres editar.");
        return;
    }

    const Player& currentPlayer = core.getPlayers()[index];
    QDialog dialog(this);
    dialog.setWindowTitle("Editar jugador");
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    auto* idNumber = new QLineEdit(QString::fromStdString(currentPlayer.idNumber), &dialog);
    auto* name = new QLineEdit(QString::fromStdString(currentPlayer.name), &dialog);
    auto* lastName = new QLineEdit(QString::fromStdString(currentPlayer.lastName), &dialog);
    auto* country = new QLineEdit(QString::fromStdString(currentPlayer.country), &dialog);
    auto* birthDate = new QDateEdit(
        QDate::fromString(QString::fromStdString(currentPlayer.birthDate), Qt::ISODate), &dialog);
    if (!birthDate->date().isValid()) birthDate->setDate(QDate::currentDate());
    birthDate->setCalendarPopup(true);
    birthDate->setDisplayFormat("yyyy-MM-dd");
    form->addRow("ID:", idNumber);
    form->addRow("Nombre:", name);
    form->addRow("Apellido:", lastName);
    form->addRow("País:", country);
    form->addRow("Fecha de nacimiento:", birthDate);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return;

    const Player player{
        idNumber->text().trimmed().toStdString(),
        name->text().trimmed().toStdString(),
        lastName->text().trimmed().toStdString(),
        country->text().trimmed().toStdString(),
        birthDate->date().toString(Qt::ISODate).toStdString(),
        currentPlayer.role
    };
    QString error;
    if (!core.updatePlayer(index, player, playersCsvPath, &error)) {
        QMessageBox::warning(this, "No se pudo editar el jugador", error);
        return;
    }

    refreshPlayersTable();
    ui->tablePlayers->selectRow(index);
    refreshSummaryReports();
    ui->statusbar->showMessage("Jugador actualizado y guardado en CSV.");
}

void MainWindow::removePlayer()
{
    const int index = ui->tablePlayers->currentRow();
    if (index < 0 || index >= core.getPlayers().size()) {
        QMessageBox::information(this, "Selecciona un jugador",
                                 "Selecciona la fila del jugador que quieres eliminar.");
        return;
    }

    const Player& player = core.getPlayers()[index];
    const QString playerName = QStringLiteral("%1 %2")
                                   .arg(QString::fromStdString(player.name),
                                        QString::fromStdString(player.lastName));
    if (QMessageBox::question(
            this, "Confirmar eliminación",
            QStringLiteral("¿Eliminar a %1 (ID: %2)?")
                .arg(playerName, QString::fromStdString(player.idNumber)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    QString error;
    if (!core.removePlayer(index, playersCsvPath, &error)) {
        QMessageBox::warning(this, "No se pudo eliminar el jugador", error);
        return;
    }

    refreshPlayersTable();
    refreshSummaryReports();
    ui->statusbar->showMessage("Jugador eliminado y CSV actualizado.");
}

void MainWindow::addContract()
{
    QString error;
    if (!showContractDialog(-1, &error) && !error.isEmpty()) {
        QMessageBox::warning(this, "No se pudo crear el contrato", error);
    }
}

void MainWindow::editSelectedContract()
{
    CsvTableView* view = findCsvTable("state_contracts.csv");
    if (!view || !view->table) return;
    const int row = view->table->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Selecciona un contrato",
                                 "Selecciona el contrato que quieres editar.");
        return;
    }

    QString error;
    if (!showContractDialog(row, &error) && !error.isEmpty()) {
        QMessageBox::warning(this, "No se pudo editar el contrato", error);
    }
}

void MainWindow::removeSelectedContract()
{
    CsvTableView* view = findCsvTable("state_contracts.csv");
    if (!view || !view->table) return;
    const int row = view->table->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "Selecciona un contrato",
                                 "Selecciona el contrato que quieres eliminar.");
        return;
    }

    CsvTableData contracts;
    QString error;
    if (!core.loadCsvTable(view->filePath, view->csvHeaders, &contracts, &error)) {
        QMessageBox::warning(this, "No se pudieron cargar los contratos", error);
        return;
    }
    if (row >= contracts.rows.size()) {
        QMessageBox::warning(this, "Contrato no disponible",
                             "La tabla cambió. Actualiza la vista e inténtalo de nuevo.");
        return;
    }

    const QString contractId = contracts.rows[row][0];
    if (QMessageBox::question(
            this, "Eliminar contrato",
            QString("¿Eliminar el contrato %1?").arg(contractId),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    contracts.rows.removeAt(row);
    if (!core.saveCsvTable(view->filePath, contracts, &error)) {
        QMessageBox::warning(this, "No se pudo eliminar el contrato", error);
        return;
    }
    refreshCsvTable(*view);
    refreshSummaryReports();
}

bool MainWindow::showContractDialog(int contractRow, QString* errorMessage)
{
    CsvTableView* contractsView = findCsvTable("state_contracts.csv");
    CsvTableView* teamsView = findCsvTable("state_teams.csv");
    if (!contractsView || !teamsView) {
        if (errorMessage) *errorMessage = "No se encontraron las tablas de contratos o equipos.";
        return false;
    }
    if (core.getPlayers().isEmpty()) {
        if (errorMessage) *errorMessage = "Agrega jugadores antes de crear contratos.";
        return false;
    }

    CsvTableData contracts;
    CsvTableData teams;
    if (!core.loadCsvTable(contractsView->filePath, contractsView->csvHeaders,
                           &contracts, errorMessage)
        || !core.loadCsvTable(teamsView->filePath, teamsView->csvHeaders,
                              &teams, errorMessage)) {
        return false;
    }
    if (contractRow >= contracts.rows.size()) {
        if (errorMessage) *errorMessage = "El contrato seleccionado ya no existe.";
        return false;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(contractRow < 0 ? "Agregar contrato" : "Editar contrato");
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    auto* playerCombo = new QComboBox(&dialog);
    for (const Player& player : core.getPlayers()) {
        const QString label =
            QString("%1 — %2 %3")
                .arg(QString::fromStdString(player.idNumber),
                     QString::fromStdString(player.name),
                     QString::fromStdString(player.lastName));
        playerCombo->addItem(label, QString::fromStdString(player.idNumber));
    }

    auto* teamCombo = new QComboBox(&dialog);
    teamCombo->addItem("Sin equipo", 0);
    for (const QStringList& team : teams.rows) {
        bool idValid = false;
        const int teamId = team[0].toInt(&idValid);
        if (!idValid) {
            if (errorMessage) *errorMessage = "La tabla de equipos contiene un ID inválido.";
            return false;
        }
        teamCombo->addItem(QString("%1 (%2)").arg(team[1], team[2]), teamId);
    }

    auto* startDate = new QDateEdit(QDate::currentDate(), &dialog);
    startDate->setCalendarPopup(true);
    startDate->setDisplayFormat("yyyy-MM-dd");
    auto* hasEndDate = new QCheckBox("Definir fecha de fin", &dialog);
    auto* endDate = new QDateEdit(QDate::currentDate(), &dialog);
    endDate->setCalendarPopup(true);
    endDate->setDisplayFormat("yyyy-MM-dd");
    endDate->setEnabled(false);
    connect(hasEndDate, &QCheckBox::toggled, endDate, &QDateEdit::setEnabled);
    auto* active = new QCheckBox("Contrato activo", &dialog);
    active->setChecked(true);

    form->addRow("Jugador:", playerCombo);
    form->addRow("Equipo:", teamCombo);
    form->addRow("Inicio:", startDate);
    form->addRow(hasEndDate, endDate);
    form->addRow(active);
    layout->addLayout(form);

    int contractId = 0;
    if (contractRow >= 0) {
        const QStringList& row = contracts.rows[contractRow];
        bool idValid = false;
        contractId = row[0].toInt(&idValid);
        if (!idValid) {
            if (errorMessage) *errorMessage = "El contrato seleccionado tiene un ID inválido.";
            return false;
        }
        const int playerIndex = playerCombo->findData(row[1]);
        if (playerIndex < 0) {
            if (errorMessage) *errorMessage = "El jugador asociado al contrato ya no existe.";
            return false;
        }
        playerCombo->setCurrentIndex(playerIndex);
        bool teamIdValid = false;
        const int teamId = row[2].toInt(&teamIdValid);
        const int teamIndex = teamIdValid ? teamCombo->findData(teamId) : -1;
        if (teamIndex < 0) {
            if (errorMessage) *errorMessage = "El equipo asociado al contrato ya no existe.";
            return false;
        }
        teamCombo->setCurrentIndex(teamIndex);
        const QDate parsedStart = QDate::fromString(row[4], Qt::ISODate);
        if (parsedStart.isValid()) startDate->setDate(parsedStart);
        const QDate parsedEnd = QDate::fromString(row[5], Qt::ISODate);
        if (parsedEnd.isValid()) {
            hasEndDate->setChecked(true);
            endDate->setDate(parsedEnd);
        }
        active->setChecked(row[6] == "1" || row[6].compare("true", Qt::CaseInsensitive) == 0);
    }

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return false;

    const QString playerId = playerCombo->currentData().toString();
    const auto playerIt = std::find_if(
        core.getPlayers().cbegin(), core.getPlayers().cend(),
        [&playerId](const Player& player) {
            return QString::fromStdString(player.idNumber) == playerId;
        });
    if (playerIt == core.getPlayers().cend()) {
        if (errorMessage) *errorMessage = "El jugador seleccionado ya no existe.";
        return false;
    }

    for (int i = 0; i < contracts.rows.size(); ++i) {
        if (i == contractRow) continue;
        const QStringList& row = contracts.rows[i];
        const bool isActive =
            row[6] == "1" || row[6].compare("true", Qt::CaseInsensitive) == 0;
        if (row[1] == playerId && isActive && active->isChecked()) {
            if (errorMessage) {
                *errorMessage = "Ese jugador ya tiene un contrato activo. "
                                "Desactiva o edita el contrato existente primero.";
            }
            return false;
        }
    }

    const QString role = QString::fromStdString(playerIt->role);
    if (role.isEmpty()) {
        if (errorMessage) {
            *errorMessage = "Asigna primero un rol al jugador en la pestaña Jugadores.";
        }
        return false;
    }
    if (hasEndDate->isChecked() && endDate->date() < startDate->date()) {
        if (errorMessage) {
            *errorMessage = "La fecha de fin no puede ser anterior a la fecha de inicio.";
        }
        return false;
    }

    if (contractRow < 0) {
        contractId = 1;
        for (const QStringList& row : contracts.rows) {
            bool idValid = false;
            const int existingId = row[0].toInt(&idValid);
            if (!idValid) {
                if (errorMessage) *errorMessage = "La tabla de contratos contiene un ID inválido.";
                return false;
            }
            contractId = qMax(contractId, existingId + 1);
        }
        contracts.rows.append(QStringList{
            QString::number(contractId), playerId,
            QString::number(teamCombo->currentData().toInt()), role,
            startDate->date().toString(Qt::ISODate),
            hasEndDate->isChecked() ? endDate->date().toString(Qt::ISODate) : QString{},
            active->isChecked() ? "1" : "0"
        });
    } else {
        contracts.rows[contractRow] = {
            QString::number(contractId), playerId,
            QString::number(teamCombo->currentData().toInt()), role,
            startDate->date().toString(Qt::ISODate),
            hasEndDate->isChecked() ? endDate->date().toString(Qt::ISODate) : QString{},
            active->isChecked() ? "1" : "0"
        };
    }

    if (!core.saveCsvTable(contractsView->filePath, contracts, errorMessage)) return false;
    refreshCsvTable(*contractsView);
    refreshSummaryReports();
    ui->statusbar->showMessage(
        contractRow < 0 ? "Contrato agregado y guardado." : "Contrato actualizado y guardado.");
    return true;
}

void MainWindow::refreshPlayersTable()
{
    const auto& players = core.getPlayers();
    ui->tablePlayers->setRowCount(players.size());
    playerIndicesById.clear();
    playerNameTrie.clear();
    playerSearchModel->setStringList({});

    for (int row = 0; row < players.size(); ++row) {
        const Player& player = players[row];
        const QString playerId = QString::fromStdString(player.idNumber).trimmed();
        const QString name = QString::fromStdString(player.name).trimmed();
        const QString lastName = QString::fromStdString(player.lastName).trimmed();
        const QString fullName = QString("%1 %2").arg(name, lastName).trimmed();
        playerIndicesById.insert(playerId.toStdString(), row);
        const std::string fullNameKey =
            fullName.toCaseFolded().toUtf8().toStdString();
        playerNameTrie.insert(fullNameKey, fullName.toStdString());
        playerNameTrie.insert(name.toCaseFolded().toUtf8().toStdString(),
                              fullName.toStdString());
        playerNameTrie.insert(lastName.toCaseFolded().toUtf8().toStdString(),
                              fullName.toStdString());
        playerNameTrie.insert(playerId.toCaseFolded().toUtf8().toStdString(),
                              playerId.toStdString());

        ui->tablePlayers->setItem(row, 0,
                                  new QTableWidgetItem(playerId));
        ui->tablePlayers->setItem(row, 1,
                                  new QTableWidgetItem(name));
        ui->tablePlayers->setItem(row, 2,
                                  new QTableWidgetItem(lastName));
        const QString country = QString::fromStdString(player.country);
        auto* countryItem = new QTableWidgetItem(country);
        const QIcon flag = countryFlagIcon(country);
        if (!flag.isNull()) countryItem->setIcon(flag);
        ui->tablePlayers->setItem(row, 3, countryItem);
        ui->tablePlayers->setItem(row, 4,
                                  new QTableWidgetItem(QString::fromStdString(player.birthDate)));
        ui->tablePlayers->setItem(row, 5,
                                  new QTableWidgetItem(QString::fromStdString(player.role)));
    }
    refreshScrimsTable();
}

void MainWindow::changeSelectedPlayerRole()
{
    const int playerIndex = ui->tablePlayers->currentRow();
    if (playerIndex < 0 || playerIndex >= core.getPlayers().size()) {
        QMessageBox::information(this, "Selecciona un jugador",
                                 "Selecciona el jugador al que quieres cambiarle el rol.");
        return;
    }

    static const QStringList roles = {"TOP", "JG", "MID", "ADC", "SUP"};
    const Player& player = core.getPlayers()[playerIndex];
    CsvTableView* contractsView = findCsvTable("state_contracts.csv");
    CsvTableData contracts;
    QString error;
    if (!contractsView
        || !core.loadCsvTable(contractsView->filePath, contractsView->csvHeaders,
                              &contracts, &error)) {
        QMessageBox::warning(this, "No se pudo leer el contrato",
                             error.isEmpty() ? "No se encontró la tabla de contratos."
                                             : error);
        return;
    }

    const QString playerId = QString::fromStdString(player.idNumber);
    int activeContractRow = -1;
    for (int row = 0; row < contracts.rows.size(); ++row) {
        const QStringList& contract = contracts.rows[row];
        const bool active = contract[6] == "1"
            || contract[6].compare("true", Qt::CaseInsensitive) == 0;
        if (contract[1] != playerId || !active) continue;
        if (activeContractRow >= 0) {
            QMessageBox::warning(
                this, "Contratos activos duplicados",
                "Este jugador tiene más de un contrato activo. Corrige los contratos "
                "antes de cambiar el rol.");
            return;
        }
        activeContractRow = row;
    }

    const QString currentRole = activeContractRow >= 0
        ? contracts.rows[activeContractRow][3]
        : QString::fromStdString(player.role);
    bool accepted = false;
    const QString newRole = QInputDialog::getItem(
        this, "Cambiar rol", "Nuevo rol:", roles,
        qMax(0, roles.indexOf(currentRole)), false, &accepted);
    if (!accepted) return;
    if (newRole == currentRole) {
        QMessageBox::information(this, "Sin cambios",
                                 "El jugador ya tiene asignado ese rol.");
        return;
    }

    if (!savePlayerRoleChange(playerIndex, newRole, "CAMBIO", 0, &error)) {
        QMessageBox::warning(this, "No se pudo cambiar el rol", error);
        return;
    }
    refreshPlayersTable();
    ui->tablePlayers->selectRow(playerIndex);
    if (CsvTableView* changes = findCsvTable("state_player_changes.csv")) {
        refreshCsvTable(*changes);
    }
    ui->statusbar->showMessage(
        "Rol actualizado en el jugador y su contrato activo; cambio guardado en la auditoría.");
}

bool MainWindow::savePlayerRoleChange(int playerIndex, const QString& newRole,
                                      const QString& action, int referenceChangeId,
                                      QString* errorMessage)
{
    if (!roleUndoHistoryValid) {
        if (errorMessage) {
            *errorMessage = "La pila de deshacer no se pudo reconstruir desde la auditoría.";
        }
        return false;
    }
    if (playerIndex < 0 || playerIndex >= core.getPlayers().size()) {
        if (errorMessage) *errorMessage = "El jugador seleccionado ya no existe.";
        return false;
    }
    if (action == "DESHACER"
        && (roleUndoStack.empty() || roleUndoStack.top() != referenceChangeId)) {
        if (errorMessage) {
            *errorMessage = "El cambio indicado no es el último cambio pendiente de deshacer.";
        }
        return false;
    }
    CsvTableView* changesView = findCsvTable("state_player_changes.csv");
    CsvTableView* contractsView = findCsvTable("state_contracts.csv");
    if (!changesView || !contractsView) {
        if (errorMessage) {
            *errorMessage = "No se encontró la tabla de auditoría o de contratos.";
        }
        return false;
    }

    CsvTableData changes;
    CsvTableData contracts;
    if (!core.loadCsvTable(changesView->filePath, changesView->csvHeaders,
                           &changes, errorMessage)
        || !core.loadCsvTable(contractsView->filePath, contractsView->csvHeaders,
                              &contracts, errorMessage)) {
        return false;
    }
    int nextChangeId = 1;
    for (const QStringList& row : changes.rows) {
        bool idValid = false;
        const int changeId = row[0].toInt(&idValid);
        if (!idValid) {
            if (errorMessage) *errorMessage = "La auditoría contiene un ID de cambio inválido.";
            return false;
        }
        nextChangeId = qMax(nextChangeId, changeId + 1);
    }

    const Player& currentPlayer = core.getPlayers()[playerIndex];
    const QString playerId = QString::fromStdString(currentPlayer.idNumber);
    int activeContractRow = -1;
    for (int row = 0; row < contracts.rows.size(); ++row) {
        const QStringList& contract = contracts.rows[row];
        const bool active = contract[6] == "1"
            || contract[6].compare("true", Qt::CaseInsensitive) == 0;
        if (contract[1] != playerId || !active) continue;
        if (activeContractRow >= 0) {
            if (errorMessage) {
                *errorMessage = "El jugador tiene más de un contrato activo; "
                                "corrige los contratos antes de cambiar el rol.";
            }
            return false;
        }
        activeContractRow = row;
    }

    const QString oldRole = activeContractRow >= 0
        ? contracts.rows[activeContractRow][3]
        : QString::fromStdString(currentPlayer.role);
    CsvTableData previousChanges = changes;
    const CsvTableData previousContracts = contracts;
    changes.rows.append({
        QString::number(nextChangeId),
        playerId,
        oldRole,
        newRole,
        QDateTime::currentDateTime().toString(Qt::ISODate),
        action,
        referenceChangeId > 0 ? QString::number(referenceChangeId) : QString{}
    });

    if (activeContractRow >= 0) {
        contracts.rows[activeContractRow][3] = newRole;
        if (!core.saveCsvTable(contractsView->filePath, contracts, errorMessage)) {
            return false;
        }
    }

    if (!core.saveCsvTable(changesView->filePath, changes, errorMessage)) {
        if (activeContractRow >= 0) {
            QString rollbackError;
            if (!core.saveCsvTable(contractsView->filePath, previousContracts,
                                   &rollbackError)
                && errorMessage) {
                *errorMessage += QStringLiteral(
                    " Además, no se pudo revertir el contrato: %1").arg(rollbackError);
            }
        }
        return false;
    }

    Player updatedPlayer = currentPlayer;
    updatedPlayer.role = newRole.toStdString();
    if (!core.updatePlayer(playerIndex, updatedPlayer, playersCsvPath, errorMessage)) {
        QString rollbackErrors;
        QString rollbackError;
        if (!core.saveCsvTable(changesView->filePath, previousChanges, &rollbackError)) {
            rollbackErrors += QStringLiteral(" auditoría: %1").arg(rollbackError);
        }
        if (activeContractRow >= 0
            && !core.saveCsvTable(contractsView->filePath, previousContracts,
                                  &rollbackError)) {
            rollbackErrors += QStringLiteral(" contrato: %1").arg(rollbackError);
        }
        if (!rollbackErrors.isEmpty() && errorMessage) {
            *errorMessage += QStringLiteral(" Además, no se pudieron revertir:%1")
                                 .arg(rollbackErrors);
        }
        return false;
    }
    if (action == "CAMBIO") {
        roleUndoStack.push(nextChangeId);
    } else if (action == "DESHACER") {
        roleUndoStack.pop();
    }
    if (activeContractRow >= 0) refreshCsvTable(*contractsView);
    refreshSummaryReports();
    return true;
}

bool MainWindow::rebuildRoleUndoStack(QString* errorMessage)
{
    roleUndoStack.clear();
    roleUndoHistoryValid = false;
    CsvTableView* changesView = findCsvTable("state_player_changes.csv");
    if (!changesView) {
        if (errorMessage) *errorMessage = "No se encontró la tabla de auditoría de roles.";
        return false;
    }

    CsvTableData changes;
    if (!core.loadCsvTable(changesView->filePath, changesView->csvHeaders,
                           &changes, errorMessage)) {
        return false;
    }

    QSet<int> seenChangeIds;
    for (const QStringList& row : changes.rows) {
        bool idValid = false;
        const int changeId = row[0].toInt(&idValid);
        if (!idValid || changeId <= 0 || seenChangeIds.contains(changeId)) {
            if (errorMessage) {
                *errorMessage = "La auditoría contiene un ID de cambio inválido o duplicado.";
            }
            roleUndoStack.clear();
            return false;
        }
        seenChangeIds.insert(changeId);

        if (row[5] == "CAMBIO") {
            roleUndoStack.push(changeId);
        } else if (row[5] == "DESHACER") {
            bool referenceValid = false;
            const int referenceId = row[6].toInt(&referenceValid);
            if (!referenceValid || roleUndoStack.empty()
                || roleUndoStack.top() != referenceId) {
                if (errorMessage) {
                    *errorMessage =
                        "La auditoría no sigue el orden LIFO esperado para deshacer cambios.";
                }
                roleUndoStack.clear();
                return false;
            }
            roleUndoStack.pop();
        } else {
            if (errorMessage) {
                *errorMessage = "La auditoría contiene una acción de rol desconocida.";
            }
            roleUndoStack.clear();
            return false;
        }
    }

    roleUndoHistoryValid = true;
    return true;
}

void MainWindow::undoLastRoleChange()
{
    CsvTableView* changesView = findCsvTable("state_player_changes.csv");
    if (!changesView) {
        QMessageBox::warning(this, "No se pudo deshacer",
                             "No se encontró la tabla de auditoría de roles.");
        return;
    }

    CsvTableData changes;
    QString error;
    if (!core.loadCsvTable(changesView->filePath, changesView->csvHeaders,
                           &changes, &error)) {
        QMessageBox::warning(this, "No se pudo deshacer", error);
        return;
    }

    if (!roleUndoHistoryValid) {
        QMessageBox::warning(
            this, "Auditoría de roles inválida",
            "No se puede deshacer porque la pila de cambios no se reconstruyó correctamente.");
        return;
    }
    if (roleUndoStack.empty()) {
        QMessageBox::information(this, "Sin cambios pendientes",
                                 "No hay cambios de rol que se puedan deshacer.");
        return;
    }

    const int targetChangeId = roleUndoStack.top();
    int targetRow = -1;
    for (int rowIndex = changes.rows.size() - 1; rowIndex >= 0; --rowIndex) {
        bool idValid = false;
        const int changeId = changes.rows[rowIndex][0].toInt(&idValid);
        if (idValid && changeId == targetChangeId
            && changes.rows[rowIndex][5] == "CAMBIO") {
            targetRow = rowIndex;
            break;
        }
    }
    if (targetRow < 0) {
        QMessageBox::warning(this, "Auditoría inválida",
                             "El último cambio de la pila no aparece en la auditoría.");
        return;
    }

    const QStringList& target = changes.rows[targetRow];
    int playerIndex = -1;
    for (int i = 0; i < core.getPlayers().size(); ++i) {
        if (QString::fromStdString(core.getPlayers()[i].idNumber) == target[1]) {
            playerIndex = i;
            break;
        }
    }
    if (playerIndex < 0) {
        QMessageBox::warning(this, "No se pudo deshacer",
                             "El jugador asociado al cambio ya no existe.");
        return;
    }

    const QString currentRole = QString::fromStdString(core.getPlayers()[playerIndex].role);
    if (currentRole != target[3]) {
        QMessageBox::warning(
            this, "No se pudo deshacer",
            "El rol actual ya no coincide con el cambio más reciente; no se modificó.");
        return;
    }

    if (QMessageBox::question(
            this, "Deshacer cambio de rol",
            QString("¿Restaurar el rol %1 a %2?")
                .arg(target[2], QString::fromStdString(core.getPlayers()[playerIndex].name)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    if (!savePlayerRoleChange(playerIndex, target[2], "DESHACER",
                              targetChangeId, &error)) {
        QMessageBox::warning(this, "No se pudo deshacer", error);
        return;
    }
    refreshPlayersTable();
    ui->tablePlayers->selectRow(playerIndex);
    refreshCsvTable(*changesView);
    ui->statusbar->showMessage("Último cambio de rol deshecho y registrado.");
}

void MainWindow::addCsvDataTabs()
{
    const QString csvDirectory = findCsvDirectory();
    const QString matchesFilePath =
        QDir(csvDirectory).filePath("state_matches.csv");
    const QStringList currentMatchHeaders = {
        "match_id", "game_mode", "game_duration", "game_creation", "patch"
    };
    if (QFile::exists(matchesFilePath)) {
        CsvTableData matches;
        QString migrationError;
        if (!core.loadCsvTable(matchesFilePath, currentMatchHeaders,
                               &matches, &migrationError)) {
            const QStringList legacyMatchHeaders = {
                "match_id", "game_mode", "game_duration", "game_creation"
            };
            if (!core.loadCsvTable(matchesFilePath, legacyMatchHeaders,
                                   &matches, &migrationError)) {
                QMessageBox::warning(this, "No se pudieron cargar las partidas",
                                     migrationError);
                return;
            }
            for (QStringList& row : matches.rows) row.append(QString{});
            matches.headers = currentMatchHeaders;
            if (!core.saveCsvTable(matchesFilePath, matches, &migrationError)) {
                QMessageBox::warning(this, "No se pudo actualizar la tabla de partidas",
                                     migrationError);
                return;
            }
        }
    }

    const QString changesFilePath =
        QDir(csvDirectory).filePath("state_player_changes.csv");
    const QStringList currentChangeHeaders = {
        "change_id", "player_id", "old_role", "new_role", "change_date",
        "action", "reference_change_id"
    };
    if (QFile::exists(changesFilePath)) {
        CsvTableData currentChanges;
        QString migrationError;
        if (!core.loadCsvTable(changesFilePath, currentChangeHeaders,
                               &currentChanges, &migrationError)) {
            const QStringList legacyHeaders = {
                "change_id", "player_id", "old_role", "new_role", "change_date"
            };
            CsvTableData legacyChanges;
            if (!core.loadCsvTable(changesFilePath, legacyHeaders,
                                   &legacyChanges, &migrationError)) {
                QMessageBox::warning(this, "No se pudo cargar la auditoría",
                                     migrationError);
                return;
            }
            for (QStringList& row : legacyChanges.rows) {
                row.append(QStringLiteral("CAMBIO"));
                row.append(QString{});
            }
            legacyChanges.headers = currentChangeHeaders;
            if (!core.saveCsvTable(changesFilePath, legacyChanges, &migrationError)) {
                QMessageBox::warning(this, "No se pudo actualizar la auditoría",
                                     migrationError);
                return;
            }
        }
    }

    csvTableViews = {
        {"Equipos", "state_teams.csv",
         {"team_id", "team_name", "league"}, {"ID equipo", "Equipo", "Liga"}},
        {"Campeones", "state_champions.csv",
         {"champion_id", "champion_name"}, {"ID campeón", "Campeón"}},
        {"Contratos", "state_contracts.csv",
         {"contract_id", "hired_id", "hiring_team_id", "role",
          "start_date", "end_date", "status"},
         {"ID contrato", "Jugador", "Equipo", "Rol",
          "Inicio", "Fin", "Activo"}},
        {"Maestrías", "state_masteries.csv",
         {"mastery_id", "lol_user_id", "champion_id", "champion_name",
          "mastery_level", "champion_points"},
         {"ID", "Invocador", "ID campeón", "Campeón", "Nivel", "Puntos"}},
        {"Partidas", "state_matches.csv",
         {"match_id", "game_mode", "game_duration", "game_creation", "patch"},
         {"ID partida", "Modo", "Duración (s)", "Fecha de creación", "Parche"}},
        {"Estadísticas", "state_stats.csv",
         {"stats_id", "match_id", "lol_user_id", "champion_id", "kills",
          "deaths", "assists", "win", "gold", "damage", "vision",
          "performance_status"},
         {"ID", "Partida", "Invocador", "Campeón", "Kills", "Deaths",
          "Assists", "Victoria", "Oro", "Daño", "Visión", "Rendimiento"}},
        {"Cambios de rol", "state_player_changes.csv",
         currentChangeHeaders,
         {"ID", "ID jugador", "Rol anterior", "Rol nuevo", "Fecha", "Acción",
          "Cambio relacionado"}}
    };

    for (int index = 0; index < csvTableViews.size(); ++index) {
        CsvTableView& view = csvTableViews[index];
        view.filePath = QDir(csvDirectory).filePath(view.fileName);
        if (view.fileName == "state_champions.csv"
            || view.fileName == "state_matches.csv") {
            CsvTableData data;
            QString error;
            if (!core.loadCsvTable(view.filePath, view.csvHeaders, &data, &error)) {
                QMessageBox::warning(this, "No se pudo preparar la tabla",
                                     QString("%1: %2").arg(view.fileName, error));
                continue;
            }
            continue;
        }

        auto* page = new QWidget(ui->dataTabs);
        auto* layout = new QVBoxLayout(page);
        layout->setContentsMargins(8, 6, 8, 8);
        layout->setSpacing(6);
        view.status = new QLabel(page);
        view.status->setWordWrap(false);
        view.status->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        view.status->setMaximumHeight(view.status->sizeHint().height());
        layout->addWidget(view.status);
        if (view.fileName == "state_masteries.csv") {
            auto* masteryFilterLayout = new QHBoxLayout;
            masteryFilterLayout->addWidget(
                new QLabel("Filtrar cuentas por campeón:", page));
            masteryChampionFilterCombo = new QComboBox(page);
            masteryChampionFilterCombo->setMinimumWidth(220);
            masteryFilterLayout->addWidget(masteryChampionFilterCombo);
            masteryFilterLayout->addStretch();
            layout->addLayout(masteryFilterLayout);
            connect(masteryChampionFilterCombo,
                    qOverload<int>(&QComboBox::currentIndexChanged), this,
                    [this]() {
                if (CsvTableView* masteryView =
                        findCsvTable(QStringLiteral("state_masteries.csv"))) {
                    refreshCsvTable(*masteryView);
                }
            });
        }
        if (view.fileName == "state_matches.csv") {
            auto* filterLayout = new QHBoxLayout;
            filterLayout->addWidget(new QLabel("Filtrar por parche:", page));
            patchFilterCombo = new QComboBox(page);
            patchFilterCombo->addItem("Todos los parches");
            patchFilterCombo->setMinimumWidth(180);
            filterLayout->addWidget(patchFilterCombo);
            filterLayout->addStretch();
            layout->addLayout(filterLayout);
            connect(patchFilterCombo, &QComboBox::currentTextChanged,
                    this, &MainWindow::applyMatchPatchFilter);
        }
        if (view.fileName == "state_contracts.csv") {
            auto* actions = new QHBoxLayout;
            view.addRowButton = new QPushButton("Agregar contrato", page);
            view.editRowButton = new QPushButton("Editar seleccionado", page);
            view.removeRowButton = new QPushButton("Eliminar seleccionado", page);
            actions->addWidget(view.addRowButton);
            actions->addWidget(view.editRowButton);
            actions->addWidget(view.removeRowButton);
            actions->addStretch();
            layout->addLayout(actions);
            connect(view.addRowButton, &QPushButton::clicked,
                    this, &MainWindow::addContract);
            connect(view.editRowButton, &QPushButton::clicked,
                    this, &MainWindow::editSelectedContract);
            connect(view.removeRowButton, &QPushButton::clicked,
                    this, &MainWindow::removeSelectedContract);
        }
        if (view.fileName == "state_stats.csv") {
            auto* downloadActions = new QHBoxLayout;
            downloadActions->setSpacing(6);
            view.downloadChampionImagesButton = new QPushButton(
                "Descargar imágenes de campeones", page);
            connect(view.downloadChampionImagesButton, &QPushButton::clicked,
                    this, &MainWindow::downloadChampionImages);
            downloadActions->addWidget(view.downloadChampionImagesButton);
            layout->addLayout(downloadActions);
            championImagesStatus = new QLabel(page);
            championImagesStatus->setWordWrap(false);
            championImagesStatus->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
            championImagesStatus->setMaximumHeight(
                championImagesStatus->sizeHint().height());
            layout->addWidget(championImagesStatus);
        }
        view.table = new QTableWidget(page);
        view.table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view.table->setAlternatingRowColors(true);
        view.table->setSelectionBehavior(QAbstractItemView::SelectRows);
        view.table->verticalHeader()->setVisible(false);
        view.table->setColumnCount(view.visibleHeaders.size());
        view.table->setHorizontalHeaderLabels(view.visibleHeaders);
        view.table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        if (view.fileName == "state_stats.csv"
            || view.fileName == "state_masteries.csv") {
            const int summonerColumn =
                view.fileName == "state_stats.csv" ? 2 : 1;
            view.table->horizontalHeader()->setSectionResizeMode(
                summonerColumn, QHeaderView::Fixed);
        }
        if (view.fileName == "state_stats.csv") {
            auto* splitter = new QSplitter(Qt::Horizontal, page);
            splitter->addWidget(view.table);
            auto* previewPanel = new QWidget(splitter);
            auto* previewLayout = new QVBoxLayout(previewPanel);
            championPreviewName = new QLabel("Vista previa del campeón", previewPanel);
            championPreviewName->setAlignment(Qt::AlignCenter);
            previewLayout->addWidget(championPreviewName);
            championPreviewImage = new QLabel(
                "Selecciona un campeón en la tabla para ver su imagen.", previewPanel);
            championPreviewImage->setAlignment(Qt::AlignCenter);
            championPreviewImage->setWordWrap(true);
            championPreviewImage->setFixedSize(300, 300);
            championPreviewImage->setFrameShape(QFrame::StyledPanel);
            previewLayout->addWidget(championPreviewImage, 0, Qt::AlignCenter);
            previewLayout->addStretch();
            previewPanel->setMinimumWidth(320);
            previewPanel->setMaximumWidth(360);
            splitter->addWidget(previewPanel);
            splitter->setStretchFactor(0, 1);
            splitter->setStretchFactor(1, 0);
            splitter->setSizes({900, 340});
            layout->addWidget(splitter);

            connect(view.table, &QTableWidget::cellClicked, this,
                    [this, table = view.table](int row, int column) {
                if (column != 3) return;
                const QTableWidgetItem* championItem = table->item(row, column);
                if (!championItem) return;
                bool keyValid = false;
                const int championKey =
                    championItem->data(Qt::UserRole).toInt(&keyValid);
                if (!keyValid) return;
                showChampionImage(championKey, championItem->text(),
                                  championPreviewName, championPreviewImage);
            });
        }
        if (view.fileName == "state_masteries.csv") {
            auto* splitter = new QSplitter(Qt::Horizontal, page);
            splitter->addWidget(view.table);
            auto* previewPanel = new QWidget(splitter);
            auto* previewLayout = new QVBoxLayout(previewPanel);
            masteryPreviewName = new QLabel("Vista previa del campeón", previewPanel);
            masteryPreviewName->setAlignment(Qt::AlignCenter);
            previewLayout->addWidget(masteryPreviewName);
            masteryPreviewImage = new QLabel(
                "Selecciona un campeón en la tabla para ver su imagen.", previewPanel);
            masteryPreviewImage->setAlignment(Qt::AlignCenter);
            masteryPreviewImage->setWordWrap(true);
            masteryPreviewImage->setFixedSize(300, 300);
            masteryPreviewImage->setFrameShape(QFrame::StyledPanel);
            previewLayout->addWidget(masteryPreviewImage, 0, Qt::AlignCenter);
            previewLayout->addStretch();
            previewPanel->setMinimumWidth(320);
            previewPanel->setMaximumWidth(360);
            splitter->addWidget(previewPanel);
            splitter->setStretchFactor(0, 1);
            splitter->setStretchFactor(1, 0);
            splitter->setSizes({900, 340});
            layout->addWidget(splitter);

            connect(view.table, &QTableWidget::cellClicked, this,
                    [this, table = view.table](int row, int column) {
                if (column != 3) return;
                const QTableWidgetItem* championItem = table->item(row, column);
                if (!championItem) return;
                bool keyValid = false;
                const int championKey =
                    championItem->data(Qt::UserRole).toInt(&keyValid);
                if (!keyValid) return;
                showChampionImage(championKey, championItem->text(),
                                  masteryPreviewName, masteryPreviewImage);
            });
        }
        else {
            if (view.fileName != "state_stats.csv") layout->addWidget(view.table);
        }
        ui->dataTabs->addTab(page, view.title);
        refreshCsvTable(view);
    }
}

void MainWindow::addSummaryReportTabs()
{
    championPatchStatsCsvPath =
        QDir(findCsvDirectory()).filePath("state_champion_patch_stats.csv");

    const auto addReport = [this](const QString& title, QTableWidget** tableOut) {
        auto* page = new QWidget(ui->dataTabs);
        auto* layout = new QVBoxLayout(page);
        auto* table = new QTableWidget(page);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setAlternatingRowColors(true);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->verticalHeader()->setVisible(false);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        layout->addWidget(table);
        ui->dataTabs->addTab(page, title);
        *tableOut = table;
    };

    addReport("Jugadores registrados", &registeredPlayersTable);
    addReport("Bajo rendimiento", &badPerformersTable);
    addReport("Agentes libres", &freeAgentsTable);

    auto* recentPage = new QWidget(ui->dataTabs);
    auto* recentLayout = new QVBoxLayout(recentPage);
    auto* selectorLayout = new QHBoxLayout;
    selectorLayout->addWidget(new QLabel("Cuenta:", recentPage));
    recentAccountCombo = new QComboBox(recentPage);
    selectorLayout->addWidget(recentAccountCombo);
    selectorLayout->addStretch();
    recentLayout->addLayout(selectorLayout);
    recentMatchesTable = new QTableWidget(recentPage);
    recentMatchesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    recentMatchesTable->setAlternatingRowColors(true);
    recentMatchesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    recentMatchesTable->verticalHeader()->setVisible(false);
    recentMatchesTable->setColumnCount(6);
    recentMatchesTable->setHorizontalHeaderLabels(
        {"Resultado", "Partida", "Campeón", "K", "D", "A"});
    recentMatchesTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::ResizeToContents);
    recentLayout->addWidget(recentMatchesTable);
    ui->dataTabs->addTab(recentPage, "Últimas cinco partidas");
    connect(recentAccountCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this]() { refreshSummaryReports(); });

    auto* comparisonPage = new QWidget(ui->dataTabs);
    auto* comparisonLayout = new QVBoxLayout(comparisonPage);
    auto* comparisonControls = new QHBoxLayout;
    comparisonControls->addWidget(new QLabel("Jugador A:", comparisonPage));
    comparisonFirstPlayerCombo = new QComboBox(comparisonPage);
    comparisonFirstPlayerCombo->setMinimumWidth(190);
    comparisonControls->addWidget(comparisonFirstPlayerCombo);
    comparisonControls->addWidget(new QLabel("Jugador B:", comparisonPage));
    comparisonSecondPlayerCombo = new QComboBox(comparisonPage);
    comparisonSecondPlayerCombo->setMinimumWidth(190);
    comparisonControls->addWidget(comparisonSecondPlayerCombo);
    comparisonControls->addWidget(new QLabel("Últimas partidas:", comparisonPage));
    kdaMatchCountSpin = new QSpinBox(comparisonPage);
    kdaMatchCountSpin->setRange(1, 1000);
    kdaMatchCountSpin->setValue(5);
    comparisonControls->addWidget(kdaMatchCountSpin);
    comparisonControls->addStretch();
    comparisonLayout->addLayout(comparisonControls);
    auto* comparisonHelp = new QLabel(
        "Compara estadísticas locales de partidas CLASSIC guardadas. "
        "El KDA se calcula como (K + A) / D sobre hasta las últimas N partidas "
        "disponibles por jugador, usando consultas de rango con un árbol de segmentos.",
        comparisonPage);
    comparisonHelp->setWordWrap(true);
    comparisonLayout->addWidget(comparisonHelp);
    playerComparisonTable = new QTableWidget(comparisonPage);
    playerComparisonTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    playerComparisonTable->setAlternatingRowColors(true);
    playerComparisonTable->verticalHeader()->setVisible(true);
    playerComparisonTable->setColumnCount(2);
    playerComparisonTable->setHorizontalHeaderLabels({"Jugador A", "Jugador B"});
    playerComparisonTable->setRowCount(7);
    playerComparisonTable->setVerticalHeaderLabels(
        {"Partidas", "Victorias", "WR", "Kills", "Deaths", "Assists", "KDA"});
    playerComparisonTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::Stretch);
    comparisonLayout->addWidget(playerComparisonTable);
    playerAnalyticsStatusLabel = new QLabel(comparisonPage);
    playerAnalyticsStatusLabel->setWordWrap(true);
    comparisonLayout->addWidget(playerAnalyticsStatusLabel);
    ui->dataTabs->addTab(comparisonPage, "Comparador de jugadores");
    connect(comparisonFirstPlayerCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this]() { refreshPlayerAnalytics(); });
    connect(comparisonSecondPlayerCombo,
            qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this]() { refreshPlayerAnalytics(); });
    connect(kdaMatchCountSpin, qOverload<int>(&QSpinBox::valueChanged),
            this, [this]() { refreshPlayerAnalytics(); });

    auto* patchPage = new QWidget(ui->dataTabs);
    auto* patchLayout = new QVBoxLayout(patchPage);
    auto* patchFilterLayout = new QHBoxLayout;
    patchFilterLayout->addWidget(new QLabel("Liga/ámbito:", patchPage));
    championPatchRegionCombo = new QComboBox(patchPage);
    championPatchRegionCombo->setMinimumWidth(140);
    patchFilterLayout->addWidget(championPatchRegionCombo);
    patchFilterLayout->addWidget(new QLabel("Parche:", patchPage));
    championPatchFilterCombo = new QComboBox(patchPage);
    championPatchFilterCombo->setMinimumWidth(180);
    patchFilterLayout->addWidget(championPatchFilterCombo);
    auto* importChampionStatsButton =
        new QPushButton("Importar CSV profesional", patchPage);
    patchFilterLayout->addWidget(importChampionStatsButton);
    patchFilterLayout->addStretch();
    patchLayout->addLayout(patchFilterLayout);
    championPatchTable = new QTableWidget(patchPage);
    championPatchTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    championPatchTable->setAlternatingRowColors(true);
    championPatchTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    championPatchTable->verticalHeader()->setVisible(false);
    championPatchTable->setColumnCount(3);
    championPatchTable->setHorizontalHeaderLabels(
        {"Campeón", "WR profesional", "Partidas analizadas"});
    championPatchTable->horizontalHeader()->setSectionResizeMode(
        QHeaderView::ResizeToContents);
    championPatchTable->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::Stretch);
    patchLayout->addWidget(championPatchTable);
    championPatchStatusLabel = new QLabel(patchPage);
    championPatchStatusLabel->setObjectName("championPatchStatus");
    championPatchStatusLabel->setWordWrap(true);
    patchLayout->addWidget(championPatchStatusLabel);
    auto* patchHelp = new QLabel(
        "El WR se calcula con victorias y apariciones de campeones en partidas "
        "profesionales; no usa SoloQ ni tus partidas guardadas. Puedes importar "
        "el CSV original de Oracle's Elixir o uno agregado "
        "(region, patch, champion_name, winrate, games). "
        "<a href=\"https://oracleselixir.com/tools/downloads\">Descargar CSV de Oracle's Elixir</a>.",
        patchPage);
    patchHelp->setObjectName("championPatchHelp");
    patchHelp->setWordWrap(true);
    patchHelp->setOpenExternalLinks(true);
    patchLayout->addWidget(patchHelp);
    ui->dataTabs->addTab(patchPage, "Winrate por parche");
    connect(championPatchRegionCombo, &QComboBox::currentTextChanged,
            this, [this]() { refreshChampionPatchReport(); });
    connect(championPatchFilterCombo, &QComboBox::currentTextChanged,
            this, [this]() { refreshChampionPatchReport(); });
    connect(importChampionStatsButton, &QPushButton::clicked,
            this, &MainWindow::importChampionPatchStats);
    refreshChampionPatchReport();
    refreshSummaryReports();
}

void MainWindow::addScrimsTab()
{
    const QString csvDirectory = findCsvDirectory();
    scrimsCsvPath = QDir(csvDirectory).filePath("state_scrims.csv");
    scrimDraftCsvPath = QDir(csvDirectory).filePath("state_scrim_draft.csv");

    auto* page = new QWidget(ui->dataTabs);
    auto* layout = new QVBoxLayout(page);
    auto* actions = new QHBoxLayout;
    auto* addButton = new QPushButton("Registrar scrim", page);
    auto* viewButton = new QPushButton("Ver scrim y draft", page);
    actions->addWidget(addButton);
    actions->addWidget(viewButton);
    actions->addStretch();
    layout->addLayout(actions);

    scrimsTable = new QTableWidget(page);
    scrimsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    scrimsTable->setAlternatingRowColors(true);
    scrimsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    scrimsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    scrimsTable->verticalHeader()->setVisible(false);
    scrimsTable->setColumnCount(7);
    scrimsTable->setHorizontalHeaderLabels(
        {"Fecha", "Rival", "Parche", "Resultado", "Marcador", "Alineación", "Notas"});
    scrimsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    scrimsTable->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    layout->addWidget(scrimsTable);

    scrimsStatusLabel = new QLabel(page);
    layout->addWidget(scrimsStatusLabel);
    ui->dataTabs->addTab(page, "Scrims");

    connect(addButton, &QPushButton::clicked, this, &MainWindow::addScrim);
    connect(viewButton, &QPushButton::clicked, this, &MainWindow::viewSelectedScrim);
    connect(scrimsTable, &QTableWidget::itemDoubleClicked, this,
            [this](QTableWidgetItem*) { viewSelectedScrim(); });

    refreshScrimsTable();
}

void MainWindow::refreshScrimsTable()
{
    if (!scrimsTable || !scrimsStatusLabel) return;

    CsvTableData scrims;
    QString error;
    if (!core.loadCsvTable(scrimsCsvPath, scrimCsvHeaders(), &scrims, &error)) {
        scrimsStatusLabel->setText(QString("No se pudieron cargar las scrims: %1").arg(error));
        return;
    }

    HashTable<std::string, std::string> playerNames;
    for (const Player& player : core.getPlayers()) {
        playerNames.insert(player.idNumber,
                           player.name + " " + player.lastName);
    }

    scrimsTable->setRowCount(scrims.rows.size());
    const QStringList lineupColumns = {
        "top_player_id", "jungle_player_id", "mid_player_id",
        "adc_player_id", "support_player_id"
    };
    for (int row = 0; row < scrims.rows.size(); ++row) {
        const QStringList& values = scrims.rows[row];
        if (values.size() != scrimCsvHeaders().size()) {
            scrimsStatusLabel->setText(
                QString("La fila %1 de scrims tiene un formato inválido.").arg(row + 2));
            scrimsTable->setRowCount(0);
            return;
        }

        QStringList lineup;
        for (int index = 0; index < lineupColumns.size(); ++index) {
            const int column = scrims.headers.indexOf(lineupColumns[index]);
            const QString playerId = values.value(column);
            if (playerId.isEmpty()) continue;
            const std::string* name = playerNames.find(playerId.toStdString());
            lineup.append(name ? QString::fromStdString(*name) : playerId);
        }

        const QStringList displayValues = {
            values.value(scrims.headers.indexOf("played_at")),
            values.value(scrims.headers.indexOf("opponent")),
            values.value(scrims.headers.indexOf("patch")),
            values.value(scrims.headers.indexOf("result")),
            QString("%1 - %2")
                .arg(values.value(scrims.headers.indexOf("our_score")),
                     values.value(scrims.headers.indexOf("opponent_score"))),
            lineup.join(", "),
            values.value(scrims.headers.indexOf("notes"))
        };
        for (int column = 0; column < displayValues.size(); ++column) {
            auto* item = new QTableWidgetItem(displayValues[column]);
            if (column == 0) {
                item->setData(Qt::UserRole,
                              values.value(scrims.headers.indexOf("scrim_id")));
            }
            scrimsTable->setItem(row, column, item);
        }
    }

    scrimsStatusLabel->setText(
        scrims.rows.isEmpty()
            ? QStringLiteral("Aún no hay scrims registradas.")
            : QString("%1 scrims registradas.").arg(scrims.rows.size()));
}

void MainWindow::addScrim()
{
    CsvTableData scrims;
    CsvTableData draft;
    CsvTableData champions;
    QString error;
    if (!core.loadCsvTable(scrimsCsvPath, scrimCsvHeaders(), &scrims, &error)
        || !core.loadCsvTable(scrimDraftCsvPath, scrimDraftCsvHeaders(), &draft, &error)) {
        QMessageBox::warning(this, "No se pudo registrar la scrim", error);
        return;
    }

    CsvTableView* championsView = findCsvTable("state_champions.csv");
    if (!championsView
        || !core.loadCsvTable(championsView->filePath,
                              {"champion_id", "champion_name"},
                              &champions, &error)) {
        QMessageBox::warning(this, "No se pudo registrar la scrim",
                             championsView ? error
                                           : QStringLiteral("No se encontró el catálogo de campeones."));
        return;
    }
    if (champions.rows.isEmpty()) {
        QMessageBox::information(this, "Catálogo vacío",
                                 "Descarga primero el catálogo de campeones para registrar el draft.");
        return;
    }
    if (core.getPlayers().isEmpty()) {
        QMessageBox::information(this, "Sin jugadores",
                                 "Registra jugadores antes de asociarlos a una scrim.");
        return;
    }

    QVector<QPair<int, QString>> championOptions;
    const int championIdColumn = champions.headers.indexOf("champion_id");
    const int championNameColumn = champions.headers.indexOf("champion_name");
    for (const QStringList& row : champions.rows) {
        bool validId = false;
        const int championId = row.value(championIdColumn).toInt(&validId);
        const QString championName = row.value(championNameColumn).trimmed();
        if (validId && championId > 0 && !championName.isEmpty()) {
            championOptions.append(qMakePair(championId, championName));
        }
    }
    if (championOptions.isEmpty()) {
        QMessageBox::warning(this, "Catálogo inválido",
                             "El catálogo no contiene campeones válidos.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Registrar scrim");
    dialog.resize(780, 700);
    auto* dialogLayout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    auto* date = new QDateEdit(QDate::currentDate(), &dialog);
    date->setCalendarPopup(true);
    auto* opponent = new QLineEdit(&dialog);
    auto* patch = new QLineEdit(&dialog);
    patch->setPlaceholderText("Ej. 15.16");
    auto* result = new QComboBox(&dialog);
    result->addItems({"Victoria", "Derrota", "Empate"});
    auto* ourScore = new QSpinBox(&dialog);
    auto* opponentScore = new QSpinBox(&dialog);
    ourScore->setRange(0, 99);
    opponentScore->setRange(0, 99);
    auto* notes = new QLineEdit(&dialog);
    notes->setPlaceholderText("Opcional");
    form->addRow("Fecha:", date);
    form->addRow("Rival:", opponent);
    form->addRow("Parche:", patch);
    form->addRow("Resultado:", result);
    form->addRow("Puntuación de nuestro equipo:", ourScore);
    form->addRow("Puntuación del rival:", opponentScore);
    form->addRow("Notas:", notes);
    dialogLayout->addLayout(form);

    auto* lineupGroup = new QGroupBox("Alineación (opcional)", &dialog);
    auto* lineupLayout = new QFormLayout(lineupGroup);
    const QStringList roles = {"Top", "Jungla", "Mid", "ADC", "Support"};
    QVector<QComboBox*> lineupCombos;
    for (const QString& role : roles) {
        auto* playerCombo = new QComboBox(lineupGroup);
        playerCombo->addItem("Sin asignar", QString{});
        for (const Player& player : core.getPlayers()) {
            playerCombo->addItem(
                QString("%1 %2 (%3)")
                    .arg(QString::fromStdString(player.name),
                         QString::fromStdString(player.lastName),
                         QString::fromStdString(player.idNumber)),
                QString::fromStdString(player.idNumber));
        }
        lineupCombos.append(playerCombo);
        lineupLayout->addRow(role + ":", playerCombo);
    }
    dialogLayout->addWidget(lineupGroup);

    auto* draftGroup = new QGroupBox("Acciones del draft (en orden)", &dialog);
    auto* draftLayout = new QVBoxLayout(draftGroup);
    auto* draftTable = new QTableWidget(draftGroup);
    draftTable->setColumnCount(4);
    draftTable->setHorizontalHeaderLabels({"Lado", "Acción", "Campeón", " "});
    draftTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    draftTable->verticalHeader()->setVisible(false);
    draftTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    draftLayout->addWidget(draftTable);
    auto* draftButtons = new QHBoxLayout;
    auto* addAction = new QPushButton("Añadir acción", draftGroup);
    auto* removeAction = new QPushButton("Quitar acción seleccionada", draftGroup);
    draftButtons->addWidget(addAction);
    draftButtons->addWidget(removeAction);
    draftButtons->addStretch();
    draftLayout->addLayout(draftButtons);
    dialogLayout->addWidget(draftGroup);

    const auto appendDraftRow = [draftTable, &championOptions]() {
        const int row = draftTable->rowCount();
        draftTable->insertRow(row);

        auto* side = new QComboBox(draftTable);
        side->addItem("Nuestro equipo", "OUR");
        side->addItem("Rival", "OPP");
        draftTable->setCellWidget(row, 0, side);

        auto* action = new QComboBox(draftTable);
        action->addItem("Pick", "PICK");
        action->addItem("Ban", "BAN");
        draftTable->setCellWidget(row, 1, action);

        auto* champion = new QComboBox(draftTable);
        champion->addItem("Selecciona campeón...", 0);
        for (const auto& option : championOptions) {
            champion->addItem(option.second, option.first);
        }
        draftTable->setCellWidget(row, 2, champion);

        auto* order = new QTableWidgetItem(QString::number(row + 1));
        order->setFlags(order->flags() & ~Qt::ItemIsEditable);
        draftTable->setItem(row, 3, order);
    };
    connect(addAction, &QPushButton::clicked, &dialog, appendDraftRow);
    connect(removeAction, &QPushButton::clicked, &dialog, [draftTable]() {
        const int row = draftTable->currentRow();
        if (row >= 0) draftTable->removeRow(row);
        for (int index = 0; index < draftTable->rowCount(); ++index) {
            draftTable->item(index, 3)->setText(QString::number(index + 1));
        }
    });

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        if (opponent->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Datos incompletos", "Indica el equipo rival.");
            return;
        }
        static const QRegularExpression patchPattern("^[0-9]+\\.[0-9]+$");
        if (!patchPattern.match(patch->text().trimmed()).hasMatch()) {
            QMessageBox::warning(&dialog, "Parche inválido",
                                 "Usa el formato mayor.menor, por ejemplo 15.16.");
            return;
        }
        const int scoreDifference = ourScore->value() - opponentScore->value();
        const QString selectedResult = result->currentText();
        if ((selectedResult == "Victoria" && scoreDifference <= 0)
            || (selectedResult == "Derrota" && scoreDifference >= 0)
            || (selectedResult == "Empate" && scoreDifference != 0)) {
            QMessageBox::warning(&dialog, "Resultado inconsistente",
                                 "El resultado debe coincidir con el marcador.");
            return;
        }

        HashSet<std::string> assignedPlayers;
        for (QComboBox* playerCombo : lineupCombos) {
            const QString playerId = playerCombo->currentData().toString();
            if (!playerId.isEmpty()
                && !assignedPlayers.insert(playerId.toStdString())) {
                QMessageBox::warning(&dialog, "Alineación inválida",
                                     "Un jugador no puede ocupar más de una posición.");
                return;
            }
        }

        HashSet<int> usedChampions;
        for (int row = 0; row < draftTable->rowCount(); ++row) {
            auto* champion = qobject_cast<QComboBox*>(draftTable->cellWidget(row, 2));
            if (!champion || champion->currentData().toInt() <= 0) {
                QMessageBox::warning(&dialog, "Draft incompleto",
                                     QString("Selecciona un campeón en la acción %1.")
                                         .arg(row + 1));
                return;
            }
            const int championId = champion->currentData().toInt();
            if (!usedChampions.insert(championId)) {
                QMessageBox::warning(&dialog, "Draft inválido",
                                     "Un campeón no puede repetirse en picks y bans.");
                return;
            }
        }
        dialog.accept();
    });
    dialogLayout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) return;

    int nextScrimId = 1;
    for (const QStringList& row : scrims.rows) {
        bool validId = false;
        const int currentId =
            row.value(scrims.headers.indexOf("scrim_id")).toInt(&validId);
        if (!validId || currentId < 1) {
            QMessageBox::warning(this, "CSV de scrims inválido",
                                 "El archivo de scrims contiene un identificador inválido.");
            return;
        }
        nextScrimId = qMax(nextScrimId, currentId + 1);
    }

    QStringList lineupIds;
    for (QComboBox* playerCombo : lineupCombos) {
        lineupIds.append(playerCombo->currentData().toString());
    }
    QStringList scrimRow = {
        QString::number(nextScrimId),
        date->date().toString(Qt::ISODate),
        opponent->text().trimmed(),
        patch->text().trimmed(),
        result->currentText(),
        QString::number(ourScore->value()),
        QString::number(opponentScore->value()),
        notes->text().trimmed()
    };
    scrimRow.append(lineupIds);

    CsvTableData updatedScrims = scrims;
    CsvTableData updatedDraft = draft;
    QVector<QStringList> newDraftRows;
    for (int row = 0; row < draftTable->rowCount(); ++row) {
        auto* side = qobject_cast<QComboBox*>(draftTable->cellWidget(row, 0));
        auto* action = qobject_cast<QComboBox*>(draftTable->cellWidget(row, 1));
        auto* champion = qobject_cast<QComboBox*>(draftTable->cellWidget(row, 2));
        newDraftRows.append({
            QString::number(nextScrimId),
            QString::number(row + 1),
            side->currentData().toString(),
            action->currentData().toString(),
            QString::number(champion->currentData().toInt()),
            champion->currentText()
        });
    }
    updatedScrims.rows.append(scrimRow);
    for (const QStringList& row : newDraftRows) updatedDraft.rows.append(row);

    if (!core.saveCsvTable(scrimDraftCsvPath, updatedDraft, &error)) {
        QMessageBox::warning(this, "No se pudo guardar el draft", error);
        return;
    }
    if (!core.saveCsvTable(scrimsCsvPath, updatedScrims, &error)) {
        QString rollbackError;
        if (!core.saveCsvTable(scrimDraftCsvPath, draft, &rollbackError)) {
            error += QString("\nNo se pudo revertir el draft: %1").arg(rollbackError);
        }
        QMessageBox::warning(this, "No se pudo guardar la scrim", error);
        return;
    }

    refreshScrimsTable();
    if (scrimsTable->rowCount() > 0) {
        scrimsTable->selectRow(scrimsTable->rowCount() - 1);
    }
}

void MainWindow::viewSelectedScrim()
{
    if (!scrimsTable || scrimsTable->currentRow() < 0) {
        QMessageBox::information(this, "Selecciona una scrim",
                                 "Selecciona una scrim de la lista para ver sus detalles.");
        return;
    }
    const QTableWidgetItem* selectedItem = scrimsTable->item(scrimsTable->currentRow(), 0);
    const QString scrimId = selectedItem
        ? selectedItem->data(Qt::UserRole).toString() : QString{};
    if (scrimId.isEmpty()) {
        QMessageBox::warning(this, "Scrim inválida",
                             "No se pudo identificar la scrim seleccionada.");
        return;
    }

    CsvTableData scrims;
    CsvTableData draft;
    QString error;
    if (!core.loadCsvTable(scrimsCsvPath, scrimCsvHeaders(), &scrims, &error)
        || !core.loadCsvTable(scrimDraftCsvPath, scrimDraftCsvHeaders(), &draft, &error)) {
        QMessageBox::warning(this, "No se pudieron cargar los detalles", error);
        return;
    }

    QStringList scrimRow;
    for (const QStringList& row : scrims.rows) {
        if (row.value(scrims.headers.indexOf("scrim_id")) == scrimId) {
            scrimRow = row;
            break;
        }
    }
    if (scrimRow.isEmpty()) {
        QMessageBox::warning(this, "Scrim no encontrada",
                             "La scrim seleccionada ya no existe en el archivo.");
        return;
    }

    HashTable<std::string, QString> playerNames;
    for (const Player& player : core.getPlayers()) {
        playerNames.insert(
            player.idNumber,
            QString("%1 %2").arg(QString::fromStdString(player.name),
                                  QString::fromStdString(player.lastName)));
    }
    const QStringList roles = {"Top", "Jungla", "Mid", "ADC", "Support"};
    const QStringList lineupColumns = {
        "top_player_id", "jungle_player_id", "mid_player_id",
        "adc_player_id", "support_player_id"
    };

    QDialog dialog(this);
    dialog.setWindowTitle(QString("Scrim vs %1").arg(
        scrimRow.value(scrims.headers.indexOf("opponent"))));
    dialog.resize(650, 540);
    auto* layout = new QVBoxLayout(&dialog);
    auto* form = new QFormLayout;
    const auto addDetail = [&](const QString& label, const QString& value) {
        auto* valueLabel = new QLabel(value.isEmpty() ? "—" : value, &dialog);
        valueLabel->setWordWrap(true);
        form->addRow(label + ":", valueLabel);
    };
    addDetail("Fecha", scrimRow.value(scrims.headers.indexOf("played_at")));
    addDetail("Parche", scrimRow.value(scrims.headers.indexOf("patch")));
    addDetail("Resultado", scrimRow.value(scrims.headers.indexOf("result")));
    addDetail("Marcador",
              QString("%1 - %2")
                  .arg(scrimRow.value(scrims.headers.indexOf("our_score")),
                       scrimRow.value(scrims.headers.indexOf("opponent_score"))));
    addDetail("Notas", scrimRow.value(scrims.headers.indexOf("notes")));
    for (int index = 0; index < roles.size(); ++index) {
        const QString playerId =
            scrimRow.value(scrims.headers.indexOf(lineupColumns[index]));
        if (playerId.isEmpty()) continue;
        const QString* name = playerNames.find(playerId.toStdString());
        addDetail(roles[index], name ? *name : playerId);
    }
    layout->addLayout(form);

    auto* draftTable = new QTableWidget(&dialog);
    draftTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    draftTable->setAlternatingRowColors(true);
    draftTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    draftTable->verticalHeader()->setVisible(false);
    draftTable->setColumnCount(4);
    draftTable->setHorizontalHeaderLabels({"Orden", "Lado", "Acción", "Campeón"});
    draftTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    layout->addWidget(draftTable);

    QVector<QPair<int, QStringList>> actions;
    for (const QStringList& row : draft.rows) {
        if (row.value(draft.headers.indexOf("scrim_id")) != scrimId) continue;
        bool validOrder = false;
        const int order =
            row.value(draft.headers.indexOf("action_order")).toInt(&validOrder);
        if (validOrder) actions.append(qMakePair(order, row));
    }
    std::stable_sort(actions.begin(), actions.end(),
                     [](const auto& left, const auto& right) {
                         return left.first < right.first;
                     });
    draftTable->setRowCount(actions.size());
    for (int row = 0; row < actions.size(); ++row) {
        const QStringList& values = actions[row].second;
        const QString side =
            values.value(draft.headers.indexOf("side")) == "OUR"
                ? QStringLiteral("Nuestro equipo") : QStringLiteral("Rival");
        const QString action =
            values.value(draft.headers.indexOf("action_type")) == "PICK"
                ? QStringLiteral("Pick") : QStringLiteral("Ban");
        const QStringList displayValues = {
            QString::number(actions[row].first),
            side,
            action,
            values.value(draft.headers.indexOf("champion_name"))
        };
        for (int column = 0; column < displayValues.size(); ++column) {
            draftTable->setItem(row, column,
                                new QTableWidgetItem(displayValues[column]));
        }
    }
    if (actions.isEmpty()) {
        draftTable->setRowCount(1);
        auto* noDraft = new QTableWidgetItem("No se registraron acciones de draft.");
        noDraft->setTextAlignment(Qt::AlignCenter);
        draftTable->setItem(0, 0, noDraft);
        draftTable->setSpan(0, 0, 1, 4);
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::refreshChampionPatchReport()
{
    if (!championPatchRegionCombo || !championPatchFilterCombo
        || !championPatchTable || !championPatchStatusLabel) {
        return;
    }

    CsvTableData data;
    QString error;
    if (!core.loadCsvTable(championPatchStatsCsvPath,
                           globalChampionStatsCsvHeaders(), &data, &error)) {
        championPatchTable->setRowCount(0);
        championPatchStatusLabel->setText(
            QString("No se pudieron cargar las estadísticas profesionales: %1").arg(error));
        return;
    }

    const QRegularExpression patchPattern(
        QStringLiteral("^[0-9]+\\.[0-9]+(?:\\.[0-9]+)?$"));
    QSet<QString> regionSet;
    QSet<QString> championKeys;
    for (int rowIndex = 0; rowIndex < data.rows.size(); ++rowIndex) {
        const QStringList& row = data.rows[rowIndex];
        const QString region = row[0].trimmed();
        const QString patch = row[1].trimmed();
        const QString championName = row[2].trimmed();
        const QString rateText = row[3].trimmed();
        bool rateValid = false;
        const double winrate = rateText.toDouble(&rateValid);
        bool gamesValid = false;
        const int games = row[4].toInt(&gamesValid);
        if (region.isEmpty() || !patchPattern.match(patch).hasMatch()
            || championName.isEmpty() || !rateValid || !std::isfinite(winrate)
            || winrate < 0.0
            || winrate > 100.0 || !gamesValid || games <= 0) {
            championPatchTable->setRowCount(0);
            championPatchStatusLabel->setText(
                QString("Datos inválidos en la fila %1 del CSV profesional.")
                    .arg(rowIndex + 2));
            return;
        }

        const QString normalizedRegion = region.toUpper();
        const QString key = normalizedRegion + QChar(0x1f) + patch
            + QChar(0x1f) + championName.toCaseFolded();
        if (championKeys.contains(key)) {
            championPatchTable->setRowCount(0);
            championPatchStatusLabel->setText(
                QString("El CSV repite el campeón %1 para %2, parche %3.")
                    .arg(championName, normalizedRegion, patch));
            return;
        }
        championKeys.insert(key);
        regionSet.insert(normalizedRegion);
    }

    if (data.rows.isEmpty()) {
        const QSignalBlocker regionBlocker(championPatchRegionCombo);
        const QSignalBlocker patchBlocker(championPatchFilterCombo);
        championPatchRegionCombo->clear();
        championPatchFilterCombo->clear();
        championPatchTable->setRowCount(0);
        championPatchStatusLabel->setText(
            "Aún no hay datos agregados. Importa un CSV para ver el WR general.");
        return;
    }

    QStringList regions = regionSet.values();
    regions.sort(Qt::CaseInsensitive);
    const QString previousRegion = championPatchRegionCombo->currentText();
    {
        const QSignalBlocker blocker(championPatchRegionCombo);
        championPatchRegionCombo->clear();
        championPatchRegionCombo->addItems(regions);
        int selectedIndex = championPatchRegionCombo->findText(
            previousRegion, Qt::MatchFixedString);
        if (selectedIndex < 0) {
            selectedIndex = championPatchRegionCombo->findText(
                QStringLiteral("GLOBAL"), Qt::MatchFixedString);
        }
        championPatchRegionCombo->setCurrentIndex(
            selectedIndex >= 0 ? selectedIndex : 0);
    }

    const QString selectedRegion = championPatchRegionCombo->currentText();
    QStringList patches;
    for (const QStringList& row : data.rows) {
        if (row[0].trimmed().compare(selectedRegion, Qt::CaseInsensitive) == 0) {
            patches.append(row[1].trimmed());
        }
    }
    std::sort(patches.begin(), patches.end(),
              [](const QString& left, const QString& right) {
                  const QStringList leftParts = left.split(QLatin1Char('.'));
                  const QStringList rightParts = right.split(QLatin1Char('.'));
                  const int leftMajor = leftParts.value(0).toInt();
                  const int rightMajor = rightParts.value(0).toInt();
                  if (leftMajor != rightMajor) return leftMajor < rightMajor;
                  const int leftMinor = leftParts.value(1).toInt();
                  const int rightMinor = rightParts.value(1).toInt();
                  if (leftMinor != rightMinor) return leftMinor < rightMinor;
                  return left < right;
              });
    patches.removeDuplicates();
    const QString previousPatch = championPatchFilterCombo->currentText();
    {
        const QSignalBlocker blocker(championPatchFilterCombo);
        championPatchFilterCombo->clear();
        championPatchFilterCombo->addItems(patches);
        int selectedIndex = championPatchFilterCombo->findText(
            previousPatch, Qt::MatchFixedString);
        if (selectedIndex < 0) selectedIndex = patches.size() - 1;
        championPatchFilterCombo->setCurrentIndex(selectedIndex);
    }

    const QString selectedPatch = championPatchFilterCombo->currentText();
    QVector<QStringList> visibleRows;
    for (const QStringList& row : data.rows) {
        if (row[0].trimmed().compare(selectedRegion, Qt::CaseInsensitive) == 0
            && row[1].trimmed() == selectedPatch) {
            visibleRows.append(row);
        }
    }
    std::stable_sort(visibleRows.begin(), visibleRows.end(),
                     [](const QStringList& left, const QStringList& right) {
        const double leftRate = left[3].toDouble();
        const double rightRate = right[3].toDouble();
        if (leftRate != rightRate) return leftRate > rightRate;
        const int leftGames = left[4].toInt();
        const int rightGames = right[4].toInt();
        if (leftGames != rightGames) return leftGames > rightGames;
        return left[2].compare(right[2], Qt::CaseInsensitive) < 0;
    });

    championPatchTable->setRowCount(visibleRows.size());
    for (int rowIndex = 0; rowIndex < visibleRows.size(); ++rowIndex) {
        const QStringList& row = visibleRows[rowIndex];
        const QStringList values = {
            row[2],
            QString("%1%").arg(row[3].toDouble(), 0, 'f', 1),
            QString::number(row[4].toInt())
        };
        for (int column = 0; column < values.size(); ++column) {
            championPatchTable->setItem(
                rowIndex, column, new QTableWidgetItem(values[column]));
        }
    }

    championPatchStatusLabel->setText(
        QString("%1 campeones · liga/ámbito %2 · parche %3 · partidas profesionales.")
            .arg(visibleRows.size())
            .arg(selectedRegion, selectedPatch));
}

void MainWindow::importChampionPatchStats()
{
    const QString sourcePath = QFileDialog::getOpenFileName(
        this, "Importar CSV de Oracle's Elixir o estadísticas agregadas",
        findCsvDirectory(),
        "Archivos CSV (*.csv)");
    if (sourcePath.isEmpty()) return;

    CsvTableData imported;
    QString error;
    if (!core.loadCsvTable(sourcePath, globalChampionStatsCsvHeaders(),
                           &imported, &error)) {
        if (!core.loadOracleElixirChampionStats(sourcePath, &imported, &error)) {
            QMessageBox::warning(
                this, "CSV de estadísticas inválido",
                QString("%1\n\nSe acepta el CSV de partidas de Oracle's Elixir "
                        "o el encabezado agregado: %2")
                    .arg(error, globalChampionStatsCsvHeaders().join(',')));
            return;
        }
    }
    if (imported.rows.isEmpty()) {
        QMessageBox::warning(this, "CSV vacío",
                             "El archivo no contiene estadísticas para importar.");
        return;
    }

    const QRegularExpression patchPattern(
        QStringLiteral("^[0-9]+\\.[0-9]+(?:\\.[0-9]+)?$"));
    QSet<QString> importedKeys;
    QSet<QString> importedGroups;
    QVector<QStringList> normalizedRows;
    for (int rowIndex = 0; rowIndex < imported.rows.size(); ++rowIndex) {
        const QStringList& row = imported.rows[rowIndex];
        const QString region = row[0].trimmed().toUpper();
        const QString patch = row[1].trimmed();
        const QString championName = row[2].trimmed();
        QString rateText = row[3].trimmed();
        if (rateText.endsWith(QLatin1Char('%'))) rateText.chop(1);
        bool rateValid = false;
        const double winrate = rateText.trimmed().toDouble(&rateValid);
        bool gamesValid = false;
        const int games = row[4].toInt(&gamesValid);
        if (region.isEmpty() || !patchPattern.match(patch).hasMatch()
            || championName.isEmpty() || !rateValid || !std::isfinite(winrate)
            || winrate < 0.0
            || winrate > 100.0 || !gamesValid || games <= 0) {
            QMessageBox::warning(
                this, "Fila de estadísticas inválida",
                QString("Revisa la fila %1: región, parche, campeón, WR (0–100) "
                        "y partidas (> 0) son obligatorios.")
                    .arg(rowIndex + 2));
            return;
        }

        const QString group = region + QChar(0x1f) + patch;
        const QString key = group + QChar(0x1f) + championName.toCaseFolded();
        if (importedKeys.contains(key)) {
            QMessageBox::warning(
                this, "Campeón duplicado",
                QString("%1 aparece más de una vez para %2, parche %3.")
                    .arg(championName, region, patch));
            return;
        }
        importedKeys.insert(key);
        importedGroups.insert(group);
        normalizedRows.append({
            region, patch, championName,
            QString::number(winrate, 'f', 4), QString::number(games)
        });
    }

    CsvTableData existing;
    if (!core.loadCsvTable(championPatchStatsCsvPath,
                           globalChampionStatsCsvHeaders(), &existing, &error)) {
        QMessageBox::warning(
            this, "No se pudo actualizar el CSV de estadísticas", error);
        return;
    }
    QVector<QStringList> mergedRows;
    for (const QStringList& row : existing.rows) {
        const QString group = row[0].trimmed().toUpper() + QChar(0x1f)
            + row[1].trimmed();
        if (!importedGroups.contains(group)) mergedRows.append(row);
    }
    for (const QStringList& row : normalizedRows) mergedRows.append(row);

    CsvTableData updated{globalChampionStatsCsvHeaders(), mergedRows};
    if (!core.saveCsvTable(championPatchStatsCsvPath, updated, &error)) {
        QMessageBox::warning(
            this, "No se pudieron guardar las estadísticas", error);
        return;
    }

    refreshChampionPatchReport();
    ui->statusbar->showMessage(
        QString("%1 filas agregadas o actualizadas desde el CSV.")
            .arg(normalizedRows.size()), 8000);
}

void MainWindow::refreshSummaryReports()
{
    CsvTableView* teamsView = findCsvTable("state_teams.csv");
    CsvTableView* contractsView = findCsvTable("state_contracts.csv");
    CsvTableView* matchesView = findCsvTable("state_matches.csv");
    CsvTableView* statsView = findCsvTable("state_stats.csv");
    CsvTableView* championsView = findCsvTable("state_champions.csv");
    if (!teamsView || !contractsView || !matchesView || !statsView
        || !championsView || !registeredPlayersTable || !badPerformersTable
        || !freeAgentsTable || !recentAccountCombo || !recentMatchesTable
        || !championPatchFilterCombo || !championPatchTable) {
        return;
    }

    refreshPlayerAnalytics();

    CsvTableData teams;
    CsvTableData contracts;
    CsvTableData matches;
    CsvTableData stats;
    CsvTableData champions;
    QString error;
    if (!core.loadCsvTable(teamsView->filePath, teamsView->csvHeaders, &teams, &error)
        || !core.loadCsvTable(contractsView->filePath, contractsView->csvHeaders,
                              &contracts, &error)
        || !core.loadCsvTable(matchesView->filePath, matchesView->csvHeaders,
                              &matches, &error)
        || !core.loadCsvTable(statsView->filePath, statsView->csvHeaders,
                              &stats, &error)
        || !core.loadCsvTable(championsView->filePath, championsView->csvHeaders,
                              &champions, &error)) {
        ui->statusbar->showMessage(
            QString("No se pudieron actualizar los informes: %1").arg(error), 10000);
        return;
    }

    QHash<int, QString> teamNames;
    for (const QStringList& row : teams.rows) teamNames.insert(row[0].toInt(), row[1]);
    QHash<QString, QStringList> activeContracts;
    for (const QStringList& row : contracts.rows) {
        const bool active = row[6] == "1"
            || row[6].compare("true", Qt::CaseInsensitive) == 0;
        if (active && !activeContracts.contains(row[1])) {
            activeContracts.insert(row[1], row);
        }
    }
    QHash<QString, const LoLUser*> usersByPlayer;
    QHash<int, const LoLUser*> usersById;
    for (const LoLUser& user : core.getLolUsers()) {
        usersByPlayer.insert(QString::fromStdString(user.playerIdNumber), &user);
        usersById.insert(user.userId, &user);
    }

    registeredPlayersTable->clear();
    registeredPlayersTable->setColumnCount(7);
    registeredPlayersTable->setHorizontalHeaderLabels(
        {"ID", "Nombre", "Riot ID", "Rango", "Winrate", "Rol", "Equipo"});
    QVector<QStringList> registeredRows;
    for (const Player& player : core.getPlayers()) {
        const QString playerId = QString::fromStdString(player.idNumber);
        const auto contractIt = activeContracts.constFind(playerId);
        const auto userIt = usersByPlayer.constFind(playerId);
        if (contractIt == activeContracts.cend() || userIt == usersByPlayer.cend()) continue;
        const QString teamName = teamNames.value((*contractIt)[2].toInt());
        if (teamName.isEmpty()) continue;
        const LoLUser& user = **userIt;
        QString riotId = QString::fromStdString(user.riotId);
        const QString tagline = QString::fromStdString(user.tagline);
        if (!tagline.isEmpty()) riotId += "#" + tagline;
        registeredRows.append({
            playerId,
            QString("%1 %2").arg(QString::fromStdString(player.name),
                                  QString::fromStdString(player.lastName)),
            riotId,
            QString::fromStdString(user.soloqRank),
            QString::number(user.winrate, 'f', 2) + "%",
            QString::fromStdString(player.role),
            teamName
        });
    }
    registeredPlayersTable->setRowCount(registeredRows.size());
    for (int row = 0; row < registeredRows.size(); ++row) {
        for (int column = 0; column < registeredRows[row].size(); ++column) {
            auto* item = new QTableWidgetItem(registeredRows[row][column]);
            if (column == 6) {
                const QIcon logo = teamLogoIcon(registeredRows[row][column]);
                if (!logo.isNull()) item->setIcon(logo);
            }
            registeredPlayersTable->setItem(row, column, item);
        }
    }

    QHash<int, QString> championNames;
    for (const QStringList& row : champions.rows) {
        championNames.insert(row[0].toInt(), row[1]);
    }
    QHash<QString, QStringList> matchData;
    for (const QStringList& row : matches.rows) matchData.insert(row[0], row);

    struct BadPerformerRow {
        QStringList values;
        int deaths = 0;
        int sequence = 0;
    };
    struct BadPerformerPriority {
        bool operator()(const BadPerformerRow& left,
                        const BadPerformerRow& right) const
        {
            if (left.deaths != right.deaths) return left.deaths > right.deaths;
            return left.sequence < right.sequence;
        }
    };
    PriorityQueue<BadPerformerRow, BadPerformerPriority> badRows;
    int badPerformerSequence = 0;
    for (const QStringList& row : stats.rows) {
        if (row[11] != "Requiere Revision") continue;
        const auto matchIt = matchData.constFind(row[1]);
        const auto userIt = usersById.constFind(row[2].toInt());
        if (matchIt == matchData.cend() || (*matchIt)[1] != "CLASSIC"
            || userIt == usersById.cend()) {
            continue;
        }
        QString riotId = QString::fromStdString((*userIt)->riotId);
        const QString tagline = QString::fromStdString((*userIt)->tagline);
        if (!tagline.isEmpty()) riotId += "#" + tagline;
        badRows.push({
            {riotId, championNames.value(row[3].toInt(), row[3]),
             row[4], row[5], row[6], row[11], row[1]},
            row[5].toInt(),
            badPerformerSequence++
        });
    }
    badPerformersTable->clear();
    badPerformersTable->setColumnCount(7);
    badPerformersTable->setHorizontalHeaderLabels(
        {"Riot ID", "Campeón", "K", "D", "A", "Estado", "Partida"});
    badPerformersTable->setRowCount(badRows.size());
    for (int row = 0; !badRows.empty(); ++row) {
        const BadPerformerRow entry = badRows.pop();
        for (int column = 0; column < entry.values.size(); ++column) {
            badPerformersTable->setItem(
                row, column, new QTableWidgetItem(entry.values[column]));
        }
    }

    struct FreeAgentRow {
        QStringList values;
        double winrate = 0;
        int sequence = 0;
    };
    struct FreeAgentPriority {
        bool operator()(const FreeAgentRow& left,
                        const FreeAgentRow& right) const
        {
            if (left.winrate != right.winrate) return left.winrate > right.winrate;
            return left.sequence < right.sequence;
        }
    };
    PriorityQueue<FreeAgentRow, FreeAgentPriority> freeRows;
    int freeAgentSequence = 0;
    for (const Player& player : core.getPlayers()) {
        const QString playerId = QString::fromStdString(player.idNumber);
        if (activeContracts.contains(playerId)) continue;
        const auto userIt = usersByPlayer.constFind(playerId);
        const double winrate = userIt == usersByPlayer.cend() ? 0.0 : (*userIt)->winrate;
        QString lastRole = QString::fromStdString(player.role);
        if (lastRole.isEmpty()) lastRole = "-";
        freeRows.push({
            {playerId,
             QString("%1 %2").arg(QString::fromStdString(player.name),
                                   QString::fromStdString(player.lastName)),
             QString::fromStdString(player.country), lastRole,
             QString::number(winrate, 'f', 2) + "%"},
            winrate,
            freeAgentSequence++
        });
    }
    freeAgentsTable->clear();
    freeAgentsTable->setColumnCount(5);
    freeAgentsTable->setHorizontalHeaderLabels(
        {"ID", "Nombre", "País", "Rol", "Winrate"});
    freeAgentsTable->setRowCount(freeRows.size());
    for (int row = 0; !freeRows.empty(); ++row) {
        const FreeAgentRow entry = freeRows.pop();
        for (int column = 0; column < entry.values.size(); ++column) {
            freeAgentsTable->setItem(
                row, column, new QTableWidgetItem(entry.values[column]));
        }
    }

    const QString selectedPlayerId = recentAccountCombo->currentData().toString();
    recentAccountCombo->blockSignals(true);
    recentAccountCombo->clear();
    for (const LoLUser& user : core.getLolUsers()) {
        const QString playerId = QString::fromStdString(user.playerIdNumber);
        QString label = QString::fromStdString(user.riotId);
        const QString tagline = QString::fromStdString(user.tagline);
        if (!tagline.isEmpty()) label += "#" + tagline;
        recentAccountCombo->addItem(label, playerId);
    }
    const int selectedIndex = recentAccountCombo->findData(selectedPlayerId);
    if (selectedIndex >= 0) recentAccountCombo->setCurrentIndex(selectedIndex);
    recentAccountCombo->blockSignals(false);

    recentMatchesTable->clearContents();
    recentMatchesTable->setRowCount(0);
    recentMatchesTable->setHorizontalHeaderLabels(
        {"Resultado", "Partida", "Campeón", "K", "D", "A"});
    if (recentAccountCombo->currentIndex() < 0) return;

    const QString recentPlayerId = recentAccountCombo->currentData().toString();
    const auto recentUserIt = usersByPlayer.constFind(recentPlayerId);
    if (recentUserIt == usersByPlayer.cend()) return;
    struct RecentMatchRow {
        QStringList values;
        qint64 creation = 0;
        int sequence = 0;
    };
    QVector<RecentMatchRow> recentRows;
    int recentMatchSequence = 0;
    for (const QStringList& row : stats.rows) {
        if (row[2].toInt() != (*recentUserIt)->userId) continue;
        const auto matchIt = matchData.constFind(row[1]);
        const QString creation = matchIt == matchData.cend() ? QString{} : (*matchIt)[3];
        recentRows.append({
            {row[7] == "1" ? "Victoria" : "Derrota",
             row[1],
             championNames.value(row[3].toInt(), row[3]),
             row[4],
             row[5],
             row[6]},
            creation.toLongLong(),
            recentMatchSequence++
        });
    }
    std::stable_sort(recentRows.begin(), recentRows.end(),
                     [](const RecentMatchRow& left, const RecentMatchRow& right) {
        if (left.creation != right.creation) return left.creation < right.creation;
        return left.sequence > right.sequence;
    });
    CircularQueue<RecentMatchRow> latestMatches(5);
    for (const RecentMatchRow& match : recentRows) latestMatches.enqueue(match);
    recentMatchesTable->setRowCount(latestMatches.size());
    for (int row = 0; row < latestMatches.size(); ++row) {
        const RecentMatchRow& match = latestMatches.at(latestMatches.size() - row - 1);
        for (int column = 0; column < match.values.size(); ++column) {
            recentMatchesTable->setItem(
                row, column, new QTableWidgetItem(match.values[column]));
        }
    }
}

void MainWindow::refreshPlayerAnalytics()
{
    if (!comparisonFirstPlayerCombo || !comparisonSecondPlayerCombo
        || !kdaMatchCountSpin || !playerComparisonTable
        || !playerAnalyticsStatusLabel) {
        return;
    }

    CsvTableView* statsView = findCsvTable(QStringLiteral("state_stats.csv"));
    CsvTableView* matchesView = findCsvTable(QStringLiteral("state_matches.csv"));
    if (!statsView || !matchesView) {
        playerAnalyticsStatusLabel->setText(
            "No se encontraron las tablas de partidas y estadísticas.");
        playerComparisonTable->setRowCount(0);
        return;
    }

    CsvTableData stats;
    CsvTableData matches;
    QString error;
    if (!core.loadCsvTable(statsView->filePath, statsView->csvHeaders,
                           &stats, &error)
        || !core.loadCsvTable(matchesView->filePath, matchesView->csvHeaders,
                              &matches, &error)) {
        playerAnalyticsStatusLabel->setText(
            QString("No se pudieron cargar las estadísticas para comparar: %1")
                .arg(error));
        playerComparisonTable->setRowCount(0);
        return;
    }

    struct PlayerMatchEntry {
        qint64 creation = 0;
        int sequence = 0;
        KdaTotals totals;
    };
    QHash<int, QString> playerByAccount;
    QHash<QString, QString> playerNames;
    for (const Player& player : core.getPlayers()) {
        const QString playerId = QString::fromStdString(player.idNumber);
        playerNames.insert(
            playerId,
            QString("%1 %2 (%3)")
                .arg(QString::fromStdString(player.name),
                     QString::fromStdString(player.lastName), playerId)
                .trimmed());
    }
    for (const LoLUser& user : core.getLolUsers()) {
        playerByAccount.insert(
            user.userId, QString::fromStdString(user.playerIdNumber));
    }

    QHash<QString, QStringList> matchById;
    for (const QStringList& row : matches.rows) matchById.insert(row[0], row);

    QHash<QString, QVector<PlayerMatchEntry>> matchesByPlayer;
    int invalidStatsRows = 0;
    int sequence = 0;
    for (const QStringList& row : stats.rows) {
        bool accountValid = false;
        const int accountId = row[2].toInt(&accountValid);
        if (!accountValid) {
            ++invalidStatsRows;
            continue;
        }
        const QString playerId = playerByAccount.value(accountId);
        if (playerId.isEmpty()) continue;

        const auto matchIt = matchById.constFind(row[1]);
        if (matchIt == matchById.cend()
            || matchIt->value(1).compare(QStringLiteral("CLASSIC"),
                                         Qt::CaseInsensitive) != 0) {
            continue;
        }
        bool durationValid = false;
        const int duration = matchIt->value(2).toInt(&durationValid);
        if (!durationValid || duration < 300) continue;

        bool killsValid = false;
        bool deathsValid = false;
        bool assistsValid = false;
        bool winValid = false;
        const qint64 kills = row[4].toLongLong(&killsValid);
        const qint64 deaths = row[5].toLongLong(&deathsValid);
        const qint64 assists = row[6].toLongLong(&assistsValid);
        const int win = row[7].toInt(&winValid);
        if (!killsValid || !deathsValid || !assistsValid || !winValid
            || kills < 0 || deaths < 0 || assists < 0
            || (win != 0 && win != 1)) {
            ++invalidStatsRows;
            continue;
        }

        bool creationValid = false;
        qint64 creation = matchIt->value(3).toLongLong(&creationValid);
        if (!creationValid) creation = 0;
        matchesByPlayer[playerId].append({
            creation,
            sequence++,
            {kills, deaths, assists, win, 1}
        });
    }

    for (auto it = matchesByPlayer.begin(); it != matchesByPlayer.end(); ++it) {
        std::stable_sort(
            it.value().begin(), it.value().end(),
            [](const PlayerMatchEntry& left, const PlayerMatchEntry& right) {
                if (left.creation != right.creation) {
                    return left.creation < right.creation;
                }
                return left.sequence < right.sequence;
            });
    }

    const QString previousFirst = comparisonFirstPlayerCombo->currentData().toString();
    const QString previousSecond = comparisonSecondPlayerCombo->currentData().toString();
    {
        const QSignalBlocker firstBlocker(comparisonFirstPlayerCombo);
        const QSignalBlocker secondBlocker(comparisonSecondPlayerCombo);
        comparisonFirstPlayerCombo->clear();
        comparisonSecondPlayerCombo->clear();
        for (const Player& player : core.getPlayers()) {
            const QString playerId = QString::fromStdString(player.idNumber);
            const QString label = playerNames.value(playerId, playerId);
            comparisonFirstPlayerCombo->addItem(label, playerId);
            comparisonSecondPlayerCombo->addItem(label, playerId);
        }
        if (comparisonFirstPlayerCombo->count() == 0) {
            comparisonFirstPlayerCombo->addItem("Sin jugadores", QString{});
            comparisonSecondPlayerCombo->addItem("Sin jugadores", QString{});
        } else {
            int firstIndex = comparisonFirstPlayerCombo->findData(previousFirst);
            if (firstIndex < 0) firstIndex = 0;
            comparisonFirstPlayerCombo->setCurrentIndex(firstIndex);

            int secondIndex = comparisonSecondPlayerCombo->findData(previousSecond);
            if (secondIndex < 0) {
                secondIndex = comparisonSecondPlayerCombo->count() > 1 ? 1 : 0;
            }
            comparisonSecondPlayerCombo->setCurrentIndex(secondIndex);
        }
    }

    const int requestedGames = kdaMatchCountSpin->value();
    const auto valuesForPlayer =
        [&matchesByPlayer, requestedGames](const QString& playerId) {
            QStringList values(7, QStringLiteral("—"));
            const auto playerMatches = matchesByPlayer.constFind(playerId);
            if (playerMatches == matchesByPlayer.cend()
                || playerMatches->isEmpty()) {
                return values;
            }

            std::vector<KdaTotals> totals;
            totals.reserve(static_cast<std::size_t>(playerMatches->size()));
            for (const PlayerMatchEntry& match : *playerMatches) {
                totals.push_back(match.totals);
            }
            const SegmentTree<KdaTotals, AddKdaTotals> tree(
                totals, KdaTotals{}, AddKdaTotals{});
            const int count = qMin(requestedGames, playerMatches->size());
            const KdaTotals summary =
                tree.query(playerMatches->size() - count, playerMatches->size());
            values = {
                QString::number(summary.games),
                QString::number(summary.wins),
                QString("%1%").arg(
                    100.0 * static_cast<double>(summary.wins) / summary.games,
                    0, 'f', 1),
                QString::number(summary.kills),
                QString::number(summary.deaths),
                QString::number(summary.assists),
                QString::number(
                    summary.deaths == 0
                        ? static_cast<double>(summary.kills + summary.assists)
                        : static_cast<double>(summary.kills + summary.assists)
                              / static_cast<double>(summary.deaths),
                    'f', 2)
            };
            return values;
        };

    const QString firstPlayerId = comparisonFirstPlayerCombo->currentData().toString();
    const QString secondPlayerId = comparisonSecondPlayerCombo->currentData().toString();
    playerComparisonTable->setColumnCount(2);
    playerComparisonTable->setHorizontalHeaderLabels({
        comparisonFirstPlayerCombo->currentText(),
        comparisonSecondPlayerCombo->currentText()
    });
    playerComparisonTable->setRowCount(7);
    const QStringList firstValues = valuesForPlayer(firstPlayerId);
    const QStringList secondValues = valuesForPlayer(secondPlayerId);
    for (int row = 0; row < 7; ++row) {
        playerComparisonTable->setItem(
            row, 0, new QTableWidgetItem(firstValues[row]));
        playerComparisonTable->setItem(
            row, 1, new QTableWidgetItem(secondValues[row]));
    }

    const int firstAvailable = matchesByPlayer.value(firstPlayerId).size();
    const int secondAvailable = matchesByPlayer.value(secondPlayerId).size();
    playerAnalyticsStatusLabel->setText(
        QString("Últimas %1 partidas CLASSIC completas guardadas: jugador A %2/%3, "
                "jugador B %4/%5.%6")
            .arg(requestedGames)
            .arg(qMin(requestedGames, firstAvailable))
            .arg(firstAvailable)
            .arg(qMin(requestedGames, secondAvailable))
            .arg(secondAvailable)
            .arg(invalidStatsRows > 0
                     ? QString(" Se omitieron %1 filas con estadísticas inválidas.")
                           .arg(invalidStatsRows)
                     : QString{}));
}

void MainWindow::refreshCsvTable(CsvTableView& view)
{
    CsvTableData data;
    QString error;
    if (!core.loadCsvTable(view.filePath, view.csvHeaders, &data, &error)) {
        if (view.table) view.table->setRowCount(0);
        if (view.status) {
            view.status->setText(
                QString("No se pudo cargar %1: %2").arg(view.fileName, error));
        }
        return;
    }
    if (!view.table) return;

    if (view.fileName == "state_masteries.csv") {
        SparseMatrix<qint64> masteriesByAccountAndChampion;
        QHash<int, QString> masteryChampionNames;
        for (const QStringList& row : data.rows) {
            bool accountValid = false;
            bool championValid = false;
            bool pointsValid = false;
            const int accountId = row[1].toInt(&accountValid);
            const int championId = row[2].toInt(&championValid);
            const qint64 points = row[5].toLongLong(&pointsValid);
            if (!accountValid || !championValid || !pointsValid || points <= 0) {
                continue;
            }
            masteriesByAccountAndChampion.set(accountId, championId, points);
            masteryChampionNames.insert(championId, row[3]);
        }

        int selectedChampionId = -1;
        if (masteryChampionFilterCombo) {
            bool previousSelectionValid = false;
            const int previousSelection =
                masteryChampionFilterCombo->currentData().toInt(
                    &previousSelectionValid);
            const QSignalBlocker blocker(masteryChampionFilterCombo);
            masteryChampionFilterCombo->clear();
            masteryChampionFilterCombo->addItem("Todos los campeones", -1);
            QVector<int> championIds = masteryChampionNames.keys().toVector();
            std::sort(championIds.begin(), championIds.end(),
                      [&masteryChampionNames](int left, int right) {
                return masteryChampionNames.value(left).compare(
                           masteryChampionNames.value(right),
                           Qt::CaseInsensitive) < 0;
            });
            for (const int championId : championIds) {
                masteryChampionFilterCombo->addItem(
                    masteryChampionNames.value(championId), championId);
            }
            int selectedIndex =
                previousSelectionValid
                    ? masteryChampionFilterCombo->findData(previousSelection)
                    : 0;
            if (selectedIndex < 0) selectedIndex = 0;
            masteryChampionFilterCombo->setCurrentIndex(selectedIndex);
            selectedChampionId =
                masteryChampionFilterCombo->currentData().toInt();
        }

        if (selectedChampionId >= 0) {
            QSet<int> accountsWithChampion;
            for (const int accountId :
                 masteriesByAccountAndChampion.rowsInColumn(selectedChampionId)) {
                accountsWithChampion.insert(accountId);
            }
            QVector<QStringList> filteredRows;
            for (const QStringList& row : data.rows) {
                if (row[2].toInt() == selectedChampionId
                    && accountsWithChampion.contains(row[1].toInt())) {
                    filteredRows.append(row);
                }
            }
            data.rows = filteredRows;
        }

        QStringList accountOrder;
        QHash<QString, QVector<QStringList>> masteriesByAccount;
        for (const QStringList& row : data.rows) {
            const QString accountId = row[1];
            if (!masteriesByAccount.contains(accountId)) {
                accountOrder.append(accountId);
            }
            masteriesByAccount[accountId].append(row);
        }

        data.rows.clear();
        for (const QString& accountId : accountOrder) {
            QVector<QStringList>& masteries = masteriesByAccount[accountId];
            std::stable_sort(
                masteries.begin(), masteries.end(),
                [](const QStringList& left, const QStringList& right) {
                    return left[5].toLongLong() > right[5].toLongLong();
                });
            const int visibleCount = qMin(5, masteries.size());
            for (int index = 0; index < visibleCount; ++index) {
                data.rows.append(masteries[index]);
            }
        }
    }

    QHash<int, QString> summonerNames;
    QHash<int, QString> championNames;
    QHash<QString, QString> playerNames;
    QHash<QString, QString> teamNames;
    if (view.fileName == "state_contracts.csv") {
        for (const Player& player : core.getPlayers()) {
            const QString playerId = QString::fromStdString(player.idNumber);
            const QString playerName =
                QString("%1 %2")
                    .arg(QString::fromStdString(player.name),
                         QString::fromStdString(player.lastName))
                    .trimmed();
            playerNames.insert(playerId, playerName);
        }

        if (CsvTableView* teamsView = findCsvTable("state_teams.csv")) {
            CsvTableData teams;
            if (!core.loadCsvTable(teamsView->filePath, teamsView->csvHeaders,
                                   &teams, &error)) {
                if (view.status) {
                    view.status->setText(
                        QString("No se pudieron cargar los nombres de equipos: %1")
                            .arg(error));
                }
                return;
            }
            for (const QStringList& team : teams.rows) {
                teamNames.insert(team[0], team[1]);
            }
        }
        teamNames.insert("0", "Sin equipo");
    }
    if (view.fileName == "state_stats.csv"
        || view.fileName == "state_masteries.csv") {
        for (const LoLUser& user : core.getLolUsers()) {
            QString summoner = QString::fromStdString(user.riotId);
            const QString tagline = QString::fromStdString(user.tagline);
            if (!tagline.isEmpty()) summoner += "#" + tagline;
            summonerNames.insert(user.userId, summoner);
        }

        if (CsvTableView* championsView = findCsvTable("state_champions.csv")) {
            CsvTableData champions;
            if (core.loadCsvTable(championsView->filePath,
                                  championsView->csvHeaders, &champions, &error)) {
                for (const QStringList& champion : champions.rows) {
                    championNames.insert(champion[0].toInt(), champion[1]);
                }
            }
        }
    }

    view.table->setRowCount(data.rows.size());
    view.table->clearSpans();
    if (view.fileName == "state_stats.csv"
        || view.fileName == "state_masteries.csv") {
        view.table->setWordWrap(false);
        int summonerColumnWidth = 0;
        const QFontMetrics metrics(view.table->font());
        for (const QString& summoner : summonerNames) {
            summonerColumnWidth =
                qMax(summonerColumnWidth, metrics.horizontalAdvance(summoner));
        }
        const int summonerColumn =
            view.fileName == "state_stats.csv" ? 2 : 1;
        view.table->setColumnWidth(summonerColumn,
                                   qMax(160, summonerColumnWidth + 24));
    }
    QVector<int> summonerGroupStarts;
    if (view.fileName == "state_stats.csv"
        || view.fileName == "state_masteries.csv") {
        summonerGroupStarts.resize(data.rows.size());
        const int accountColumn =
            view.fileName == "state_stats.csv" ? 2 : 1;
        const int summonerColumn = accountColumn;
        for (int row = 0; row < data.rows.size();) {
            const QString accountId = data.rows[row][accountColumn];
            int groupEnd = row + 1;
            while (groupEnd < data.rows.size()
                   && data.rows[groupEnd][accountColumn] == accountId) {
                ++groupEnd;
            }
            for (int groupedRow = row; groupedRow < groupEnd; ++groupedRow) {
                summonerGroupStarts[groupedRow] = row;
            }
            if (groupEnd - row > 1) {
                view.table->setSpan(row, summonerColumn, groupEnd - row, 1);
            }
            row = groupEnd;
        }
    }

    for (int row = 0; row < data.rows.size(); ++row) {
        for (int column = 0; column < data.rows[row].size(); ++column) {
            const int summonerColumn =
                view.fileName == "state_stats.csv" ? 2 : 1;
            if ((view.fileName == "state_stats.csv"
                 || view.fileName == "state_masteries.csv")
                && column == summonerColumn
                && summonerGroupStarts[row] != row) {
                continue;
            }
            QString text = data.rows[row][column];
            if (view.fileName == "state_masteries.csv" && column == 0) {
                text = QString::number(row + 1);
            } else if (view.fileName == "state_matches.csv" && column == 4
                       && text.isEmpty()) {
                text = "Sin parche";
            } else if ((view.fileName == "state_stats.csv" && column == 2)
                || (view.fileName == "state_masteries.csv" && column == 1)) {
                const QString summoner = summonerNames.value(text.toInt(), text);
                text = summoner;
            } else if (view.fileName == "state_stats.csv" && column == 3) {
                text = championNames.value(text.toInt(), text);
            } else if (view.fileName == "state_masteries.csv" && column == 3) {
                bool championKeyValid = false;
                const int championKey =
                    data.rows[row][2].toInt(&championKeyValid);
                if (championKeyValid) {
                    text = championNames.value(championKey, text);
                }
            } else if (view.fileName == "state_contracts.csv" && column == 1) {
                text = playerNames.value(text, text);
            } else if (view.fileName == "state_contracts.csv" && column == 2) {
                text = teamNames.value(text, text);
            }
            auto* item = new QTableWidgetItem(text);
            if ((view.fileName == "state_stats.csv" && column == 2)
                || (view.fileName == "state_masteries.csv" && column == 1)) {
                const QString accountId = data.rows[row][column];
                item->setToolTip(summonerNames.value(accountId.toInt(), accountId));
                item->setTextAlignment(Qt::AlignCenter);
            }
            if ((view.fileName == "state_stats.csv" && column == 3)
                || (view.fileName == "state_masteries.csv" && column == 3)) {
                bool championKeyValid = false;
                const int keyColumn =
                    view.fileName == "state_stats.csv" ? column : 2;
                const int championKey =
                    data.rows[row][keyColumn].toInt(&championKeyValid);
                if (championKeyValid) {
                    item->setData(Qt::UserRole, championKey);
                    item->setToolTip("Haz clic para mostrar la imagen del campeón.");
                }
            }
            if (view.fileName == "state_teams.csv" && column == 1) {
                const QIcon logo = teamLogoIcon(text);
                if (!logo.isNull()) item->setIcon(logo);
            }
            view.table->setItem(row, column, item);
        }
    }
    view.status->setText(
        data.rows.isEmpty()
            ? QString("%1: sin registros.").arg(view.title)
            : QString("%1 registros cargados desde %2.")
                  .arg(data.rows.size()).arg(view.fileName));

    if (view.fileName == "state_matches.csv" && patchFilterCombo) {
        const QString currentFilter = patchFilterCombo->currentText();
        QSet<QString> patches;
        for (const QStringList& row : data.rows) {
            patches.insert(row[4].isEmpty() ? QStringLiteral("Sin parche") : row[4]);
        }
        QStringList sortedPatches = patches.values();
        sortedPatches.sort(Qt::CaseInsensitive);
        {
            const QSignalBlocker blocker(patchFilterCombo);
            patchFilterCombo->clear();
            patchFilterCombo->addItem("Todos los parches");
            patchFilterCombo->addItems(sortedPatches);
            const int index = patchFilterCombo->findText(currentFilter);
            patchFilterCombo->setCurrentIndex(index >= 0 ? index : 0);
        }
        applyMatchPatchFilter();
    }
}

void MainWindow::applyMatchPatchFilter()
{
    CsvTableView* matchesView = findCsvTable("state_matches.csv");
    if (!matchesView || !matchesView->table || !patchFilterCombo) return;

    const QString selectedPatch = patchFilterCombo->currentText();
    for (int row = 0; row < matchesView->table->rowCount(); ++row) {
        const QTableWidgetItem* patchItem = matchesView->table->item(row, 4);
        const QString rowPatch = patchItem ? patchItem->text() : QStringLiteral("Sin parche");
        matchesView->table->setRowHidden(
            row, selectedPatch != "Todos los parches" && rowPatch != selectedPatch);
    }
}

void MainWindow::downloadChampionCatalog()
{
    CsvTableView* championsView = nullptr;
    for (CsvTableView& view : csvTableViews) {
        if (view.fileName == "state_champions.csv") {
            championsView = &view;
            break;
        }
    }
    if (!championsView) return;
    if (downloadingChampionCatalogInBackground) return;

    downloadingChampionCatalogInBackground = true;
    const auto report = [this, championsView](const QString& message) {
        downloadingChampionCatalogInBackground = false;
        if (championsView->status) {
            championsView->status->setText(message);
        } else {
            ui->statusbar->showMessage(message, 10000);
        }
        if (championsView->downloadButton) {
            championsView->downloadButton->setEnabled(true);
        }
    };
    if (championsView->downloadButton) {
        championsView->downloadButton->setEnabled(false);
    }
    if (championsView->status) {
        championsView->status->setText("Consultando la versión actual de Data Dragon...");
    } else {
        ui->statusbar->showMessage("Consultando la versión actual de Data Dragon...");
    }
    auto* versionsReply = networkManager.get(
        QNetworkRequest(QUrl("https://ddragon.leagueoflegends.com/api/versions.json")));
    connect(versionsReply, &QNetworkReply::finished, this,
            [this, versionsReply, championsView, report]() {
        const QByteArray versionsBody = versionsReply->readAll();
        if (versionsReply->error() != QNetworkReply::NoError) {
            report(QString("No se pudo consultar Data Dragon: %1")
                       .arg(versionsReply->errorString()));
            versionsReply->deleteLater();
            return;
        }

        QJsonParseError versionsParseError;
        const QJsonDocument versionsDocument =
            QJsonDocument::fromJson(versionsBody, &versionsParseError);
        if (versionsParseError.error != QJsonParseError::NoError
            || !versionsDocument.isArray() || versionsDocument.array().isEmpty()) {
            report("Data Dragon devolvió una lista de versiones inválida.");
            versionsReply->deleteLater();
            return;
        }
        const QString version = versionsDocument.array().first().toString();
        versionsReply->deleteLater();

        const QUrl championsUrl(
            QString("https://ddragon.leagueoflegends.com/cdn/%1/data/es_MX/champion.json")
                .arg(version));
        const QString downloadMessage =
            QString("Descargando campeones de Data Dragon %1...").arg(version);
        if (championsView->status) {
            championsView->status->setText(downloadMessage);
        } else {
            ui->statusbar->showMessage(downloadMessage);
        }
        auto* championsReply = networkManager.get(QNetworkRequest(championsUrl));
        connect(championsReply, &QNetworkReply::finished, this,
                [this, championsReply, championsView, version, report]() {
            const QByteArray body = championsReply->readAll();
            if (championsReply->error() != QNetworkReply::NoError) {
                report(QString("No se pudo descargar el catálogo: %1")
                           .arg(championsReply->errorString()));
                championsReply->deleteLater();
                return;
            }

            QJsonParseError parseError;
            const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                report("Data Dragon devolvió un catálogo JSON inválido.");
                championsReply->deleteLater();
                return;
            }

            const QJsonObject championObjects =
                document.object().value("data").toObject();
            CsvTableData data;
            data.headers = championsView->csvHeaders;
            for (const QJsonValue& value : championObjects) {
                const QJsonObject champion = value.toObject();
                const QString id = champion.value("key").toString();
                const QString name = champion.value("name").toString();
                if (!id.isEmpty() && !name.isEmpty()) data.rows.append({id, name});
            }
            if (data.rows.isEmpty()) {
                report("El catálogo recibido no contiene campeones válidos.");
                championsReply->deleteLater();
                return;
            }
            std::sort(data.rows.begin(), data.rows.end(),
                      [](const QStringList& first, const QStringList& second) {
                return first[0].toInt() < second[0].toInt();
            });

            QString error;
            if (!core.saveCsvTable(championsView->filePath, data, &error)) {
                report(QString("No se pudo guardar el catálogo: %1").arg(error));
                championsReply->deleteLater();
                return;
            }

            refreshCsvTable(*championsView);
            report(QString("%1 campeones cargados desde Data Dragon %2 y guardados en CSV.")
                       .arg(data.rows.size()).arg(version));
            if (CsvTableView* statsView = findCsvTable("state_stats.csv")) {
                refreshCsvTable(*statsView);
            }
            championsReply->deleteLater();
        });
    });
}

void MainWindow::downloadChampionImages()
{
    CsvTableView* statsView = findCsvTable("state_stats.csv");
    if (!statsView || !statsView->downloadChampionImagesButton
        || !championImagesStatus) {
        return;
    }
    if (!championImageQueue.isEmpty()) return;

    championImageErrors.clear();
    championImageProcessed = 0;
    championImageSkipped = 0;
    championImageDownloaded = 0;
    championImageDownloadTotal = 0;
    championImageDirectory = QDir(findCsvDirectory()).filePath(
        "../assets/champion_images");
    if (!QDir().mkpath(championImageDirectory)) {
        const QString message =
            QString("No se pudo crear la carpeta de imágenes: %1")
                .arg(championImageDirectory);
        championImagesStatus->setText(message);
        QMessageBox::warning(this, "No se pudieron descargar las imágenes", message);
        return;
    }

    statsView->downloadChampionImagesButton->setEnabled(false);
    championImagesStatus->setText("Consultando la versión y el catálogo de Data Dragon...");
    auto* versionsReply = networkManager.get(QNetworkRequest(
        QUrl("https://ddragon.leagueoflegends.com/api/versions.json")));
    connect(versionsReply, &QNetworkReply::finished, this,
            [this, versionsReply, statsView]() {
        const QByteArray versionsBody = versionsReply->readAll();
        if (versionsReply->error() != QNetworkReply::NoError) {
            const QString error = versionsReply->errorString();
            versionsReply->deleteLater();
            championImagesStatus->setText(
                QString("No se pudo consultar Data Dragon: %1").arg(error));
            statsView->downloadChampionImagesButton->setEnabled(true);
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument versionsDocument =
            QJsonDocument::fromJson(versionsBody, &parseError);
        if (parseError.error != QJsonParseError::NoError
            || !versionsDocument.isArray() || versionsDocument.array().isEmpty()) {
            versionsReply->deleteLater();
            championImagesStatus->setText(
                "Data Dragon devolvió una lista de versiones inválida.");
            statsView->downloadChampionImagesButton->setEnabled(true);
            return;
        }
        const QString version = versionsDocument.array().first().toString();
        championImageVersion = version;
        versionsReply->deleteLater();

        const QUrl catalogUrl(
            QString("https://ddragon.leagueoflegends.com/cdn/%1/data/es_MX/champion.json")
                .arg(version));
        auto* catalogReply = networkManager.get(QNetworkRequest(catalogUrl));
        connect(catalogReply, &QNetworkReply::finished, this,
                [this, catalogReply, version, statsView]() {
            const QByteArray body = catalogReply->readAll();
            if (catalogReply->error() != QNetworkReply::NoError) {
                const QString error = catalogReply->errorString();
                catalogReply->deleteLater();
                championImagesStatus->setText(
                    QString("No se pudo descargar el catálogo: %1").arg(error));
                statsView->downloadChampionImagesButton->setEnabled(true);
                return;
            }

            QJsonParseError parseError;
            const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                catalogReply->deleteLater();
                championImagesStatus->setText(
                    "Data Dragon devolvió un catálogo JSON inválido.");
                statsView->downloadChampionImagesButton->setEnabled(true);
                return;
            }

            const QJsonObject championObjects =
                document.object().value("data").toObject();
            QRegularExpression validChampionId(QStringLiteral("^[A-Za-z0-9]+$"));
            for (const QJsonValue& value : championObjects) {
                const QJsonObject champion = value.toObject();
                const QString championId = champion.value("id").toString();
                bool keyValid = false;
                const int championKey =
                    champion.value("key").toString().toInt(&keyValid);
                if (validChampionId.match(championId).hasMatch() && keyValid) {
                    championImageQueue.append(championId);
                    championImageIdsByKey.insert(championKey, championId);
                } else {
                    championImageErrors.append(
                        QString("Se omitió un identificador de campeón inválido: %1")
                            .arg(championId));
                }
            }
            catalogReply->deleteLater();
            if (championImageQueue.isEmpty()) {
                championImagesStatus->setText(
                    "El catálogo recibido no contiene identificadores válidos.");
                statsView->downloadChampionImagesButton->setEnabled(true);
                return;
            }

            championImageDownloadTotal = championImageQueue.size();
            championImagesStatus->setText(
                QString("Descargando imágenes de %1 campeones (Data Dragon %2)...")
                    .arg(championImageDownloadTotal).arg(version));
            processNextChampionImage();
        });
    });
}

void MainWindow::processNextChampionImage()
{
    CsvTableView* statsView = findCsvTable("state_stats.csv");
    if (!statsView || !statsView->downloadChampionImagesButton
        || !championImagesStatus) {
        return;
    }
    if (championImageQueue.isEmpty()) {
        QString summary =
            QString("Imágenes descargadas: %1; ya existentes: %2; errores: %3. Carpeta: %4")
                .arg(championImageDownloaded)
                .arg(championImageSkipped)
                .arg(championImageErrors.size())
                .arg(QDir::toNativeSeparators(championImageDirectory));
        if (!championImageErrors.isEmpty()) {
            summary += QStringLiteral("\n") + championImageErrors.mid(0, 10).join("; ");
            if (championImageErrors.size() > 10) {
                summary += QStringLiteral("; y %1 errores más.")
                               .arg(championImageErrors.size() - 10);
            }
        }
        championImagesStatus->setText(summary);
        statsView->downloadChampionImagesButton->setEnabled(true);
        ui->statusbar->showMessage(
            QString("Descarga de imágenes terminada: %1 de %2 procesadas.")
                .arg(championImageProcessed).arg(championImageDownloadTotal),
            10000);
        return;
    }

    const QString championId = championImageQueue.takeFirst();
    const QString imagePath =
        QDir(championImageDirectory).filePath(championId + QStringLiteral(".png"));
    if (QFile::exists(imagePath)) {
        ++championImageSkipped;
        ++championImageProcessed;
        championImagesStatus->setText(
            QString("Procesadas %1 de %2 imágenes...")
                .arg(championImageProcessed).arg(championImageDownloadTotal));
        processNextChampionImage();
        return;
    }

    championImagesStatus->setText(
        QString("Descargando %1 (%2 de %3)...")
            .arg(championId)
            .arg(championImageProcessed + 1)
            .arg(championImageDownloadTotal));
    const QUrl imageUrl(
        QString("https://ddragon.leagueoflegends.com/cdn/") +
        championImageVersion +
        QStringLiteral("/img/champion/") + championId + QStringLiteral(".png"));
    auto* imageReply = networkManager.get(QNetworkRequest(imageUrl));
    connect(imageReply, &QNetworkReply::finished, this,
            [this, imageReply, championId, imagePath]() {
        const QByteArray body = imageReply->readAll();
        if (imageReply->error() != QNetworkReply::NoError) {
            championImageErrors.append(
                QString("%1: %2").arg(championId, imageReply->errorString()));
        } else if (!body.startsWith(QByteArray::fromHex("89504e470d0a1a0a"))) {
            championImageErrors.append(
                QString("%1: la respuesta no es un PNG válido").arg(championId));
        } else {
            QSaveFile imageFile(imagePath);
            if (!imageFile.open(QIODevice::WriteOnly)
                || imageFile.write(body) != body.size()
                || !imageFile.commit()) {
                const QString error = imageFile.errorString();
                imageFile.cancelWriting();
                championImageErrors.append(
                    QString("%1: no se pudo guardar la imagen: %2")
                        .arg(championId, error));
            } else {
                ++championImageDownloaded;
            }
        }
        imageReply->deleteLater();
        ++championImageProcessed;
        processNextChampionImage();
    });
}

void MainWindow::showChampionImage(int championKey, const QString& championName,
                                   QLabel* previewName, QLabel* previewImage)
{
    const auto showImage =
        [this, championName, previewName, previewImage](const QString& championId) {
        const QString imagePath = QDir(findCsvDirectory()).filePath(
            QStringLiteral("../assets/champion_images/") + championId
            + QStringLiteral(".png"));
        if (!QFile::exists(imagePath)) {
            const QString message =
                QString("No se encontró la imagen de %1. Usa «Descargar imágenes de "
                        "campeones» en Estadísticas y vuelve a intentarlo.")
                    .arg(championName);
            setChampionPreview(championName, {}, previewName, previewImage);
            if (previewName == championPreviewName && championImagesStatus) {
                championImagesStatus->setText(message);
            }
            return;
        }
        setChampionPreview(championName, imagePath, previewName, previewImage);
        if (previewName == championPreviewName && championImagesStatus) {
            championImagesStatus->setText(
                QString("Mostrando la imagen de %1.").arg(championName));
        }
    };

    const auto cachedId = championImageIdsByKey.constFind(championKey);
    if (cachedId != championImageIdsByKey.cend()) {
        showImage(*cachedId);
        return;
    }

    if (!championImageIdsByKey.isEmpty()) {
        const QString message =
            "El identificador no aparece en el catálogo de Data Dragon.";
        setChampionPreview(championName, {}, previewName, previewImage);
        if (previewName == championPreviewName && championImagesStatus) {
            championImagesStatus->setText(message);
        }
        return;
    }

    if (previewName == championPreviewName && championImagesStatus) {
        championImagesStatus->setText("Buscando la imagen del campeón en Data Dragon...");
    }
    auto* versionsReply = networkManager.get(QNetworkRequest(
        QUrl("https://ddragon.leagueoflegends.com/api/versions.json")));
    connect(versionsReply, &QNetworkReply::finished, this,
            [this, versionsReply, championKey, championName, previewName,
             previewImage, showImage]() {
        const QByteArray versionsBody = versionsReply->readAll();
        if (versionsReply->error() != QNetworkReply::NoError) {
            const QString error = versionsReply->errorString();
            versionsReply->deleteLater();
            const QString message =
                QString("No se pudo consultar Data Dragon: %1").arg(error);
            setChampionPreview(championName, {}, previewName, previewImage);
            if (previewName == championPreviewName && championImagesStatus) {
                championImagesStatus->setText(message);
            }
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument versionsDocument =
            QJsonDocument::fromJson(versionsBody, &parseError);
        if (parseError.error != QJsonParseError::NoError
            || !versionsDocument.isArray() || versionsDocument.array().isEmpty()) {
            versionsReply->deleteLater();
            const QString message =
                "Data Dragon devolvió una lista de versiones inválida.";
            setChampionPreview(championName, {}, previewName, previewImage);
            if (previewName == championPreviewName && championImagesStatus) {
                championImagesStatus->setText(message);
            }
            return;
        }
        const QString version = versionsDocument.array().first().toString();
        versionsReply->deleteLater();

        const QUrl catalogUrl(
            QString("https://ddragon.leagueoflegends.com/cdn/%1/data/es_MX/champion.json")
                .arg(version));
        auto* catalogReply = networkManager.get(QNetworkRequest(catalogUrl));
        connect(catalogReply, &QNetworkReply::finished, this,
                [this, catalogReply, championKey, championName, previewName,
                 previewImage, showImage]() {
            const QByteArray body = catalogReply->readAll();
            if (catalogReply->error() != QNetworkReply::NoError) {
                const QString error = catalogReply->errorString();
                catalogReply->deleteLater();
                const QString message =
                    QString("No se pudo descargar el catálogo de campeones: %1")
                        .arg(error);
                setChampionPreview(championName, {}, previewName, previewImage);
                if (previewName == championPreviewName && championImagesStatus) {
                    championImagesStatus->setText(message);
                }
                return;
            }

            QJsonParseError parseError;
            const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                catalogReply->deleteLater();
                const QString message =
                    "Data Dragon devolvió un catálogo JSON inválido.";
                setChampionPreview(championName, {}, previewName, previewImage);
                if (previewName == championPreviewName && championImagesStatus) {
                    championImagesStatus->setText(message);
                }
                return;
            }

            const QJsonObject championObjects =
                document.object().value("data").toObject();
            for (const QJsonValue& value : championObjects) {
                const QJsonObject champion = value.toObject();
                bool keyValid = false;
                const int key = champion.value("key").toString().toInt(&keyValid);
                const QString id = champion.value("id").toString();
                if (keyValid && !id.isEmpty()) {
                    championImageIdsByKey.insert(key, id);
                }
            }
            catalogReply->deleteLater();

            const auto championId = championImageIdsByKey.constFind(championKey);
            if (championId == championImageIdsByKey.cend()) {
                const QString message =
                    "El campeón no aparece en el catálogo de Data Dragon.";
                setChampionPreview(championName, {}, previewName, previewImage);
                if (previewName == championPreviewName && championImagesStatus) {
                    championImagesStatus->setText(message);
                }
                return;
            }
            showImage(*championId);
        });
    });
}

void MainWindow::setChampionPreview(const QString& championName,
                                    const QString& imagePath,
                                    QLabel* previewName, QLabel* previewImage)
{
    if (!previewName || !previewImage) return;
    previewName->setText(championName);
    const QPixmap sourceImage(imagePath);
    if (sourceImage.isNull()) {
        previewImage->setPixmap(QPixmap());
        previewImage->setText(
            QString("No hay imagen local para %1.\nDescárgala desde el botón superior.")
                .arg(championName));
        return;
    }
    previewImage->setText(QString{});
    previewImage->setPixmap(sourceImage.scaled(
        previewImage->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

MainWindow::CsvTableView* MainWindow::findCsvTable(const QString& fileName)
{
    for (CsvTableView& view : csvTableViews) {
        if (view.fileName == fileName) return &view;
    }
    return nullptr;
}

void MainWindow::downloadRiotStatistics()
{
    if (downloadingRiotStats) return;
    if (core.getLolUsers().isEmpty()) {
        QMessageBox::information(this, "No hay cuentas",
                                 "Primero agrega cuentas de LoL para descargar sus estadísticas.");
        return;
    }

    if (!ensureRiotApiKey()) return;

    bool accepted = false;
    const int matchLimit = QInputDialog::getInt(
        this, "Descargar datos",
        "¿Cuántas partidas recientes por cuenta quieres descargar?",
        10, 1, 100, 1, &accepted);
    if (!accepted) return;
    if (QMessageBox::question(
            this, "Confirmar descarga",
            QString("Se actualizarán las cuentas y se descargarán maestrías y hasta "
                    "%1 partidas por cada una de las %2 cuentas. Esto puede tardar varios "
                    "minutos. ¿Continuar?")
                .arg(matchLimit).arg(core.getLolUsers().size()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    riotStatsQueue.clear();
    for (int index = 0; index < core.getLolUsers().size(); ++index) {
        riotStatsQueue.enqueue(index);
    }
    riotStatsMatchLimit = matchLimit;
    riotStatsAccountTotal = riotStatsQueue.size();
    riotStatsAccountSuccesses = 0;
    riotStatsErrors.clear();
    downloadingRiotStats = true;

    ui->updateLolAccountButton->setEnabled(false);
    ui->updateAllLolAccountsButton->setEnabled(false);
    ui->tableLolUsers->setEnabled(false);
    downloadDataButton->setEnabled(false);
    ui->statusbar->showMessage("Descargando datos de Riot...");
    processNextRiotStatsAccount();
}

void MainWindow::processNextRiotStatsAccount()
{
    if (riotStatsQueue.empty()) {
        const int failed = riotStatsAccountTotal - riotStatsAccountSuccesses;
        downloadingRiotStats = false;
        ui->updateLolAccountButton->setEnabled(true);
        ui->updateAllLolAccountsButton->setEnabled(true);
        ui->tableLolUsers->setEnabled(true);
        downloadDataButton->setEnabled(true);
        refreshLolUsersTable();
        for (const QString& fileName : {
                 QStringLiteral("state_masteries.csv"),
                 QStringLiteral("state_stats.csv")}) {
            if (CsvTableView* view = findCsvTable(fileName)) {
                refreshCsvTable(*view);
            }
        }
        refreshSummaryReports();
        if (CsvTableView* statsView = findCsvTable("state_stats.csv")) {
            statsView->status->setText(
                QString("%1 de %2 cuentas sincronizadas. Maestrías, partidas y estadísticas "
                        "se guardan en sus CSV. %3")
                    .arg(riotStatsAccountSuccesses)
                    .arg(riotStatsAccountTotal)
                    .arg(failed == 0 ? QString()
                                     : QString("Fallos: %1").arg(riotStatsErrors.join("; "))));
        }
        ui->statusbar->showMessage(
            failed == 0
                ? QString("Descarga de datos completada: %1 cuentas actualizadas.")
                      .arg(riotStatsAccountSuccesses)
                : QString("Descarga finalizada: %1 de %2 cuentas actualizadas.")
                      .arg(riotStatsAccountSuccesses).arg(riotStatsAccountTotal),
            15000);
        return;
    }

    riotStatsAccountIndex = riotStatsQueue.dequeue();
    riotStatsCurrentErrors.clear();
    const LoLUser user = core.getLolUsers()[riotStatsAccountIndex];
    const QString riotId = QString::fromStdString(user.riotId).trimmed();
    const QString tagline = QString::fromStdString(user.tagline).trimmed();
    const QString puuid = QString::fromStdString(user.puuid).trimmed();
    const int current = riotStatsAccountTotal - riotStatsQueue.size();

    CsvTableView* statsView = findCsvTable("state_stats.csv");
    if (!statsView) {
        finishRiotStatsAccount(riotStatsAccountIndex,
                               "No se encontró la tabla de estadísticas.");
        return;
    }
    statsView->status->setText(
        QString("Cuenta %1 de %2: %3#%4")
            .arg(current).arg(riotStatsAccountTotal).arg(riotId, tagline));
    ui->statusbar->showMessage(
        QString("Descargando datos de Riot: cuenta %1 de %2 (%3#%4)...")
            .arg(current).arg(riotStatsAccountTotal).arg(riotId, tagline));

    if (riotId.isEmpty() || tagline.isEmpty()) {
        finishRiotStatsAccount(riotStatsAccountIndex, "Riot ID o tagline vacío.");
        return;
    }
    if (!puuid.isEmpty()) {
        riotStatsPuuid = puuid;
        fetchRiotMasteries(riotStatsAccountIndex, riotStatsPuuid);
        return;
    }

    const QString encodedRiotId = QString::fromLatin1(QUrl::toPercentEncoding(riotId));
    const QString encodedTagline = QString::fromLatin1(QUrl::toPercentEncoding(tagline));
    const QUrl accountUrl(QStringLiteral(
        "https://americas.api.riotgames.com/riot/account/v1/accounts/by-riot-id/%1/%2")
                              .arg(encodedRiotId, encodedTagline));
    QNetworkRequest request(accountUrl);
    request.setRawHeader("X-Riot-Token", riotApiKey);
    const int accountIndex = riotStatsAccountIndex;
    QNetworkReply* reply = networkManager.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, accountIndex]() {
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            const QString error = riotReplyError(reply, body);
            reply->deleteLater();
            finishRiotStatsAccount(accountIndex, error);
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        const QString puuid = document.object().value("puuid").toString();
        reply->deleteLater();
        if (parseError.error != QJsonParseError::NoError || puuid.isEmpty()) {
            finishRiotStatsAccount(accountIndex, "Riot no devolvió un PUUID válido.");
            return;
        }

        LoLUser updatedUser = core.getLolUsers()[accountIndex];
        updatedUser.puuid = puuid.toStdString();
        QString error;
        if (!core.updateLolUser(accountIndex, updatedUser,
                                lolUsersCsvPath, &error)) {
            finishRiotStatsAccount(
                accountIndex, QString("No se pudo guardar el PUUID: %1").arg(error));
            return;
        }
        refreshLolUsersTable();
        riotStatsPuuid = puuid;
        fetchRiotMasteries(accountIndex, puuid);
    });
}

void MainWindow::fetchRiotMasteries(int accountIndex, const QString& puuid)
{
    CsvTableView* masteriesView = findCsvTable("state_masteries.csv");
    if (!masteriesView) {
        finishRiotStatsAccount(accountIndex, "No se encontró la tabla de maestrías.");
        return;
    }

    const QString encodedPuuid = QString::fromLatin1(QUrl::toPercentEncoding(puuid));
    const QUrl url(QStringLiteral(
        "https://la1.api.riotgames.com/lol/champion-mastery/v4/"
        "champion-masteries/by-puuid/%1?count=10").arg(encodedPuuid));
    QNetworkRequest request(url);
    request.setRawHeader("X-Riot-Token", riotApiKey);
    QNetworkReply* reply = networkManager.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, accountIndex, puuid]() {
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            const QString error = riotReplyError(reply, body);
            reply->deleteLater();
            finishRiotStatsAccount(accountIndex, error);
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
            reply->deleteLater();
            finishRiotStatsAccount(accountIndex,
                                   "Riot devolvió un formato de maestrías inesperado.");
            return;
        }
        reply->deleteLater();

        CsvTableView* masteriesView = findCsvTable("state_masteries.csv");
        CsvTableView* championsView = findCsvTable("state_champions.csv");
        if (!masteriesView) {
            finishRiotStatsAccount(accountIndex, "No se encontró la tabla de maestrías.");
            return;
        }
        CsvTableData masteries;
        QString error;
        if (!core.loadCsvTable(masteriesView->filePath,
                               masteriesView->csvHeaders, &masteries, &error)) {
            finishRiotStatsAccount(accountIndex, error);
            return;
        }
        const int userId = core.getLolUsers()[accountIndex].userId;
        for (int i = masteries.rows.size() - 1; i >= 0; --i) {
            if (masteries.rows[i][1].toInt() == userId) masteries.rows.removeAt(i);
        }

        QHash<int, QString> championNames;
        if (championsView) {
            CsvTableData champions;
            if (core.loadCsvTable(championsView->filePath,
                                  championsView->csvHeaders, &champions, &error)) {
                for (const QStringList& champion : champions.rows) {
                    championNames.insert(champion[0].toInt(), champion[1]);
                }
            }
        }

        int nextMasteryId = 1;
        for (const QStringList& row : masteries.rows) {
            bool idValid = false;
            const int id = row[0].toInt(&idValid);
            if (!idValid) {
                finishRiotStatsAccount(accountIndex,
                                       "Hay un ID de maestría inválido en el CSV.");
                return;
            }
            nextMasteryId = qMax(nextMasteryId, id + 1);
        }
        for (const QJsonValue& value : document.array()) {
            const QJsonObject mastery = value.toObject();
            const int championId = mastery.value("championId").toInt();
            masteries.rows.append({
                QString::number(nextMasteryId++),
                QString::number(userId),
                QString::number(championId),
                championNames.value(championId, QString::number(championId)),
                QString::number(mastery.value("championLevel").toInt()),
                QString::number(mastery.value("championPoints").toInt())
            });
        }
        if (!core.saveCsvTable(masteriesView->filePath, masteries, &error)) {
            finishRiotStatsAccount(
                accountIndex, QString("No se pudieron guardar las maestrías: %1").arg(error));
            return;
        }
        refreshCsvTable(*masteriesView);
        fetchRiotMatchIds(accountIndex, puuid);
    });
}

void MainWindow::fetchRiotMatchIds(int accountIndex, const QString& puuid)
{
    CsvTableView* matchesView = findCsvTable("state_matches.csv");
    CsvTableView* statsView = findCsvTable("state_stats.csv");
    if (!matchesView || !statsView) {
        finishRiotStatsAccount(accountIndex, "No se encontraron las tablas de partidas o estadísticas.");
        return;
    }

    QString error;
    if (!core.loadCsvTable(matchesView->filePath, matchesView->csvHeaders,
                           &riotStatsMatches, &error)
        || !core.loadCsvTable(statsView->filePath, statsView->csvHeaders,
                              &riotStatsRows, &error)) {
        finishRiotStatsAccount(accountIndex, error);
        return;
    }

    const QString encodedPuuid = QString::fromLatin1(QUrl::toPercentEncoding(puuid));
    const QUrl url(QStringLiteral(
        "https://americas.api.riotgames.com/lol/match/v5/matches/by-puuid/%1/ids"
        "?start=0&count=%2").arg(encodedPuuid).arg(riotStatsMatchLimit));
    QNetworkRequest request(url);
    request.setRawHeader("X-Riot-Token", riotApiKey);
    QNetworkReply* reply = networkManager.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, accountIndex, puuid]() {
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            const QString error = riotReplyError(reply, body);
            reply->deleteLater();
            finishRiotStatsAccount(accountIndex, error);
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
            reply->deleteLater();
            finishRiotStatsAccount(accountIndex,
                                   "Riot devolvió un formato de historial inesperado.");
            return;
        }
        riotStatsMatchIds.clear();
        for (const QJsonValue& value : document.array()) {
            const QString matchId = value.toString();
            if (!matchId.isEmpty()) riotStatsMatchIds.append(matchId);
        }
        reply->deleteLater();
        riotStatsMatchIndex = 0;
        fetchNextRiotMatch(accountIndex, puuid);
    });
}

void MainWindow::fetchNextRiotMatch(int accountIndex, const QString& puuid)
{
    const int userId = core.getLolUsers()[accountIndex].userId;
    while (riotStatsMatchIndex < riotStatsMatchIds.size()) {
        const QString& matchId = riotStatsMatchIds[riotStatsMatchIndex];
        const bool statsAlreadySaved = std::any_of(
            riotStatsRows.rows.cbegin(), riotStatsRows.rows.cend(),
            [matchId, userId](const QStringList& row) {
                return row[1] == matchId && row[2].toInt() == userId;
            });
        const bool patchAlreadySaved = std::any_of(
            riotStatsMatches.rows.cbegin(), riotStatsMatches.rows.cend(),
            [matchId](const QStringList& row) {
                return row[0] == matchId && row.size() > 4
                    && !row[4].trimmed().isEmpty();
            });
        if (!statsAlreadySaved || !patchAlreadySaved) break;
        ++riotStatsMatchIndex;
    }

    if (riotStatsMatchIndex >= riotStatsMatchIds.size()) {
        if (riotStatsCurrentErrors.isEmpty()) ++riotStatsAccountSuccesses;
        finishRiotStatsAccount(accountIndex);
        return;
    }

    const QString matchId = riotStatsMatchIds[riotStatsMatchIndex];
    CsvTableView* statsView = findCsvTable("state_stats.csv");
    if (statsView) {
        statsView->status->setText(
            QString("Descargando partida %1 de %2 para la cuenta %3...")
                .arg(riotStatsMatchIndex + 1)
                .arg(riotStatsMatchIds.size())
                .arg(QString::fromStdString(core.getLolUsers()[accountIndex].riotId)));
    }

    const QString encodedMatchId = QString::fromLatin1(QUrl::toPercentEncoding(matchId));
    const QUrl url(QStringLiteral(
        "https://americas.api.riotgames.com/lol/match/v5/matches/%1").arg(encodedMatchId));
    QNetworkRequest request(url);
    request.setRawHeader("X-Riot-Token", riotApiKey);
    QNetworkReply* reply = networkManager.get(request);
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, accountIndex, puuid, matchId, userId]() {
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            const QString error = riotReplyError(reply, body);
            reply->deleteLater();
            riotStatsCurrentErrors.append(QString("%1: %2").arg(matchId, error));
            ++riotStatsMatchIndex;
            QTimer::singleShot(1100, this, [this, accountIndex, puuid]() {
                fetchNextRiotMatch(accountIndex, puuid);
            });
            return;
        }

        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
        const QJsonObject info = document.object().value("info").toObject();
        const QJsonArray participants = info.value("participants").toArray();
        if (parseError.error != QJsonParseError::NoError || info.isEmpty()) {
            reply->deleteLater();
            riotStatsCurrentErrors.append(
                QString("%1: detalle de partida inválido").arg(matchId));
            ++riotStatsMatchIndex;
            QTimer::singleShot(1100, this, [this, accountIndex, puuid]() {
                fetchNextRiotMatch(accountIndex, puuid);
            });
            return;
        }

        QJsonObject participant;
        for (const QJsonValue& value : participants) {
            const QJsonObject item = value.toObject();
            if (item.value("puuid").toString() == puuid) {
                participant = item;
                break;
            }
        }
        if (participant.isEmpty()) {
            reply->deleteLater();
            riotStatsCurrentErrors.append(
                QString("%1: no se encontró la cuenta en los participantes").arg(matchId));
            ++riotStatsMatchIndex;
            QTimer::singleShot(1100, this, [this, accountIndex, puuid]() {
                fetchNextRiotMatch(accountIndex, puuid);
            });
            return;
        }
        reply->deleteLater();

        CsvTableView* matchesView = findCsvTable("state_matches.csv");
        CsvTableView* statsView = findCsvTable("state_stats.csv");
        if (!matchesView || !statsView) {
            finishRiotStatsAccount(accountIndex,
                                   "No se encontraron las tablas de partidas o estadísticas.");
            return;
        }

        CsvTableData updatedMatches = riotStatsMatches;
        const QStringList versionParts =
            info.value("gameVersion").toString().split(QLatin1Char('.'));
        const QString patch = versionParts.size() >= 2
            ? versionParts[0] + QLatin1Char('.') + versionParts[1]
            : QString{};
        auto matchIt = std::find_if(
            updatedMatches.rows.begin(), updatedMatches.rows.end(),
            [&matchId](const QStringList& row) { return row[0] == matchId; });
        if (matchIt == updatedMatches.rows.end()) {
            updatedMatches.rows.append({
                matchId,
                info.value("gameMode").toString(),
                QString::number(info.value("gameDuration").toInt()),
                QString::number(info.value("gameCreation").toVariant().toLongLong()),
                patch
            });
        } else if (matchIt->size() >= 5 && (*matchIt)[4].trimmed().isEmpty()) {
            (*matchIt)[4] = patch;
        }

        int nextStatsId = 1;
        for (const QStringList& row : riotStatsRows.rows) {
            bool idValid = false;
            const int id = row[0].toInt(&idValid);
            if (!idValid) {
                riotStatsCurrentErrors.append(
                    QString("%1: hay un ID de estadísticas inválido en el CSV").arg(matchId));
                ++riotStatsMatchIndex;
                QTimer::singleShot(1100, this, [this, accountIndex, puuid]() {
                    fetchNextRiotMatch(accountIndex, puuid);
                });
                return;
            }
            nextStatsId = qMax(nextStatsId, id + 1);
        }

        CsvTableData updatedStats = riotStatsRows;
        const int kills = participant.value("kills").toInt();
        const int deaths = participant.value("deaths").toInt();
        const int assists = participant.value("assists").toInt();
        QString performanceStatus = "Estable";
        if (deaths >= 15) {
            performanceStatus = "Requiere Revision";
        } else if (kills + assists > deaths * 3) {
            performanceStatus = "Excelente Rendimiento";
        }
        QStringList statRow = {
            QString::number(nextStatsId),
            matchId,
            QString::number(userId),
            QString::number(participant.value("championId").toInt()),
            QString::number(kills),
            QString::number(deaths),
            QString::number(assists),
            participant.value("win").toBool() ? "1" : "0",
            QString::number(participant.value("goldEarned").toInt()),
            QString::number(participant.value("totalDamageDealtToChampions").toInt()),
            QString::number(participant.value("visionScore").toInt()),
            performanceStatus
        };
        auto existingStatsIt = std::find_if(
            updatedStats.rows.begin(), updatedStats.rows.end(),
            [&matchId, userId](const QStringList& row) {
                return row[1] == matchId && row[2].toInt() == userId;
            });
        if (existingStatsIt != updatedStats.rows.end()) {
            statRow[0] = (*existingStatsIt)[0];
            *existingStatsIt = statRow;
        } else {
            updatedStats.rows.append(statRow);
        }

        QString error;
        if (!core.saveCsvTable(matchesView->filePath, updatedMatches, &error)) {
            riotStatsCurrentErrors.append(
                QString("%1: no se pudo guardar la partida: %2").arg(matchId, error));
        } else if (!core.saveCsvTable(statsView->filePath, updatedStats, &error)) {
            riotStatsMatches = updatedMatches;
            refreshCsvTable(*matchesView);
            riotStatsCurrentErrors.append(
                QString("%1: no se pudieron guardar las estadísticas: %2").arg(matchId, error));
        } else {
            riotStatsMatches = updatedMatches;
            riotStatsRows = updatedStats;
            refreshCsvTable(*matchesView);
            refreshCsvTable(*statsView);
            refreshSummaryReports();
        }

        ++riotStatsMatchIndex;
        QTimer::singleShot(1100, this, [this, accountIndex, puuid]() {
            fetchNextRiotMatch(accountIndex, puuid);
        });
    });
}

void MainWindow::finishRiotStatsAccount(int accountIndex, const QString& error)
{
    if (!error.isEmpty()) riotStatsCurrentErrors.append(error);
    if (!riotStatsCurrentErrors.isEmpty()) {
        const LoLUser& user = core.getLolUsers()[accountIndex];
        riotStatsErrors.append(
            QString("%1#%2: %3")
                .arg(QString::fromStdString(user.riotId),
                     QString::fromStdString(user.tagline),
                     riotStatsCurrentErrors.join(", ")));
    }
    riotStatsPuuid.clear();
    riotStatsMatchIds.clear();
    if (riotStatsQueue.empty()) {
        processNextRiotStatsAccount();
        return;
    }
    QTimer::singleShot(1100, this, &MainWindow::processNextRiotStatsAccount);
}

MainWindow::~MainWindow()
{
    delete ui;
}
