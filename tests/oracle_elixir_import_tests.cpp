#include "esports_core.h"

#include <QFile>
#include <QTemporaryDir>

#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

bool writeCsv(const QString& path, const QByteArray& contents)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Text)
        && file.write(contents) == contents.size();
}

const QStringList* findRow(const CsvTableData& table,
                           const QString& region,
                           const QString& champion)
{
    for (const QStringList& row : table.rows) {
        if (row[0] == region && row[2] == champion) return &row;
    }
    return nullptr;
}

void testOracleElixirAggregation()
{
    QTemporaryDir directory;
    require(directory.isValid(), "temporary directory creation failed");
    const QString path = directory.filePath(QStringLiteral("oracle.csv"));
    const QByteArray csv =
        "gameid,league,patch,position,champion,result,notes\n"
        "g1,LCK,26.1,top,Garen,1,\n"
        "g1,LCK,26.1,team,,1,\n"
        "g2,LCK,26.1,mid,Ahri,0,\n"
        "g3,LCK,26.1,mid,Ahri,1,\n"
        "g4,LEC,26.1,mid,Ahri,1,\n";
    require(writeCsv(path, csv), "test CSV write failed");

    EsportsCore core;
    CsvTableData stats;
    QString error;
    require(core.loadOracleElixirChampionStats(path, &stats, &error),
            "Oracle's Elixir aggregation failed");

    const QStringList* globalAhri = findRow(stats, QStringLiteral("GLOBAL"),
                                            QStringLiteral("Ahri"));
    const QStringList* lckAhri = findRow(stats, QStringLiteral("LCK"),
                                         QStringLiteral("Ahri"));
    const QStringList* lecAhri = findRow(stats, QStringLiteral("LEC"),
                                         QStringLiteral("Ahri"));
    require(globalAhri && globalAhri->at(3) == QStringLiteral("66.6667")
                && globalAhri->at(4) == QStringLiteral("3"),
            "global winrate or game count is incorrect");
    require(lckAhri && lckAhri->at(3) == QStringLiteral("50.0000")
                && lckAhri->at(4) == QStringLiteral("2"),
            "league winrate or game count is incorrect");
    require(lecAhri && lecAhri->at(3) == QStringLiteral("100.0000")
                && lecAhri->at(4) == QStringLiteral("1"),
            "team rows should not affect professional champion stats");
}

void testOracleElixirRequiredColumns()
{
    QTemporaryDir directory;
    require(directory.isValid(), "temporary directory creation failed");
    const QString path = directory.filePath(QStringLiteral("invalid.csv"));
    require(writeCsv(path, "gameid,league,patch,position,result\n"),
            "test CSV write failed");

    EsportsCore core;
    CsvTableData stats;
    QString error;
    require(!core.loadOracleElixirChampionStats(path, &stats, &error)
                && error.contains(QStringLiteral("champion")),
            "missing Oracle's Elixir columns should be reported");
}
}

int main()
{
    try {
        testOracleElixirAggregation();
        testOracleElixirRequiredColumns();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
