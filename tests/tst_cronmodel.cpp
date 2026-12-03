#include "CronModel.h"
#include "Crontab.h"

#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <vector>

namespace {

TCommand *addCommand(Crontab &crontab, const QString &time, const QString &command)
{
    auto cmnd = std::make_unique<TCommand>(time, crontab.getCronOwner(), command, QString(), &crontab);
    TCommand *raw = cmnd.get();
    crontab.getTCommands().push_back(std::move(cmnd));
    return raw;
}

} // namespace

class TstCronModel : public QObject
{
    Q_OBJECT

private slots:
    void oneUserIndexRejectsNegativeRow();
    void replaceTablesInvalidatesIndexes();
    void oneUserIndexRejectsOutOfRangeRow();
    void multiUserChildIndexRejectsNegativeRow();
    void oneUserIndexRejectsOutOfRangeColumn();
    void multiUserCommandHasNoChildren();
    void multiUserNonZeroColumnHasNoChildren();
    void insertAddsRowAtRequestedPosition();
    void insertUsesColumnZeroParent();
    void removeShiftsToNextRowOrReturnsInvalid();
    void dropMimeDataMovesCommandAndReturnsTrue();
    void movingBetweenTablesMarksBothForSave();
    void rejectDropsWithoutLiveSource();
    void refuseMovesInvolvingRestrictedTables();
};

void TstCronModel::oneUserIndexRejectsNegativeRow()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");

    CronModel model(&crontabs);

    QVERIFY(!model.index(-1, 0, QModelIndex()).isValid());
    QVERIFY(model.index(0, 0, QModelIndex()).isValid());
}

void TstCronModel::oneUserIndexRejectsOutOfRangeRow()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");

    CronModel model(&crontabs);

    QVERIFY(!model.index(1, 0, QModelIndex()).isValid());
}

void TstCronModel::multiUserChildIndexRejectsNegativeRow()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");

    CronModel model(&crontabs);

    QModelIndex cronIdx = model.index(0, 0, QModelIndex());
    QVERIFY(cronIdx.isValid());
    QVERIFY(!model.index(-1, 0, cronIdx).isValid());
    QVERIFY(model.index(0, 0, cronIdx).isValid());
}

void TstCronModel::oneUserIndexRejectsOutOfRangeColumn()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");

    CronModel model(&crontabs);
    QVERIFY(model.index(0, model.columnCount({}) - 1).isValid());
    QVERIFY(!model.index(0, -1).isValid());
    QVERIFY(!model.index(0, model.columnCount({})).isValid());
}

void TstCronModel::multiUserCommandHasNoChildren()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");

    CronModel model(&crontabs);
    const auto table = model.index(0, 0);
    const auto command = model.index(0, 0, table);
    QVERIFY(command.isValid());
    QCOMPARE(model.rowCount(command), 0);
    QVERIFY(!model.index(0, 0, command).isValid());
}

void TstCronModel::multiUserNonZeroColumnHasNoChildren()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");

    CronModel model(&crontabs);
    const auto table = model.index(0, 1);
    QVERIFY(table.isValid());
    QCOMPARE(model.rowCount(table), 0);
    QVERIFY(!model.index(0, 0, table).isValid());
}

void TstCronModel::insertAddsRowAtRequestedPosition()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");

    CronModel model(&crontabs);

    QModelIndex first = model.index(0, 0, QModelIndex());
    auto *inserted = new TCommand("0 1 * * *", QString(), "echo two", QString(), crontabs[0].get());
    QModelIndex insertedIdx = model.insertTCommand(first, inserted);

    QCOMPARE(model.rowCount(QModelIndex()), 2);
    QCOMPARE(insertedIdx.row(), 1);
    QCOMPARE(model.getTCommand(insertedIdx), inserted);
}

void TstCronModel::insertUsesColumnZeroParent()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    crontabs.push_back(std::make_unique<Crontab>());

    CronModel model(&crontabs);
    const auto table = model.index(1, 0);
    const auto selected = model.index(1, 1);
    QSignalSpy insertedSpy(&model, &CronModel::rowsInserted);
    auto *command = new TCommand("0 1 * * *", QString(), "echo new", QString(), crontabs[1].get());
    const auto inserted = model.insertTCommand(selected, command);

    QVERIFY(inserted.isValid());
    QCOMPARE(inserted.parent(), table);
    QCOMPARE(model.rowCount(table), 1);
    QCOMPARE(model.getTCommand(inserted), command);
    QCOMPARE(insertedSpy.count(), 1);
    QCOMPARE(insertedSpy.at(0).at(0).value<QModelIndex>(), table);
}

void TstCronModel::removeShiftsToNextRowOrReturnsInvalid()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    addCommand(*crontabs[0], "0 0 * * *", "echo one");
    addCommand(*crontabs[0], "0 1 * * *", "echo two");

    CronModel model(&crontabs);

    QModelIndex first = model.index(0, 0, QModelIndex());
    QModelIndex next = model.removeCommand(first);
    QCOMPARE(model.rowCount(QModelIndex()), 1);
    QVERIFY(next.isValid());
    QCOMPARE(model.data(model.index(next.row(), CronModel::Command, QModelIndex()), Qt::DisplayRole).toString(),
             QStringLiteral("echo two"));

    QModelIndex last = model.index(0, 0, QModelIndex());
    QModelIndex afterLast = model.removeCommand(last);
    QCOMPARE(model.rowCount(QModelIndex()), 0);
    QVERIFY(!afterLast.isValid());
}

void TstCronModel::dropMimeDataMovesCommandAndReturnsTrue()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    TCommand *cmndA = addCommand(*crontabs[0], "0 0 * * *", "echo a");
    addCommand(*crontabs[0], "0 1 * * *", "echo b");

    CronModel model(&crontabs);

    QModelIndex dragIdx = model.searchTCommand(cmndA);
    QVERIFY(dragIdx.isValid());
    model.dragTCommand(dragIdx);

    QSignalSpy moveSpy(&model, &CronModel::moveTCommand);

    // Drop at the end of the list (row == rowCount), moving "echo a" after "echo b".
    bool dropped = model.dropMimeData(nullptr, Qt::MoveAction, model.rowCount(QModelIndex()), 0, QModelIndex());

    QVERIFY(dropped);
    QCOMPARE(moveSpy.count(), 1);
    QCOMPARE(model.rowCount(QModelIndex()), 2);
    QCOMPARE(model.data(model.index(1, CronModel::Command, QModelIndex()), Qt::DisplayRole).toString(),
             QStringLiteral("echo a"));
}

void TstCronModel::movingBetweenTablesMarksBothForSave()
{
    std::vector<std::unique_ptr<Crontab>> crontabs;
    crontabs.push_back(std::make_unique<Crontab>());
    crontabs.push_back(std::make_unique<Crontab>());
    auto *job = addCommand(*crontabs[0], "@daily", "echo moved");
    CronModel model(&crontabs);
    model.dragTCommand(model.searchTCommand(job));
    QVERIFY(model.dropMimeData(nullptr, Qt::MoveAction, -1, 0, model.index(1, 0)));
    QVERIFY(crontabs[0]->isChanged());
    QVERIFY(crontabs[1]->isChanged());
    QVERIFY(crontabs[0]->getTCommands().empty());
    QCOMPARE(crontabs[1]->getTCommands().size(), size_t(1));
}

void TstCronModel::refuseMovesInvolvingRestrictedTables()
{
    std::vector<std::unique_ptr<Crontab>> tables;
    tables.push_back(std::make_unique<Crontab>());
    tables.push_back(std::make_unique<Crontab>());
    tables[0]->setup(QStringLiteral("@daily echo first\n"));
    tables[1]->setup(QStringLiteral("@daily echo second\nMAILTO=ops\n"));
    CronModel model(&tables);
    for (int row = 0; row < 2; ++row) {
        model.dragTCommand(model.index(0, 0, model.index(row, 0)));
        QVERIFY(!model.dropMimeData(nullptr, Qt::MoveAction, -1, 0, model.index(1 - row, 0)));
        QCOMPARE(tables[row]->getTCommands().size(), size_t(1));
        QVERIFY(!tables[row]->isChanged());
    }
}

void TstCronModel::replaceTablesInvalidatesIndexes()
{
    std::vector<std::unique_ptr<Crontab>> tables;
    tables.push_back(std::make_unique<Crontab>());
    tables.push_back(std::make_unique<Crontab>());
    CronModel model(&tables);
    auto *old = tables[0].get();
    auto *retained = tables[1].get();
    QPersistentModelIndex index(model.index(0, 0));
    std::vector<std::unique_ptr<Crontab>> replacements(2);
    replacements[0] = std::make_unique<Crontab>();
    model.replaceTables(replacements);
    QVERIFY(!index.isValid());
    QCOMPARE(tables[1].get(), retained);
    QCOMPARE(replacements[0].get(), old);
}

void TstCronModel::rejectDropsWithoutLiveSource()
{
    std::vector<std::unique_ptr<Crontab>> tables;
    tables.push_back(std::make_unique<Crontab>());
    addCommand(*tables[0], "@daily", "echo first");
    addCommand(*tables[0], "@daily", "echo second");
    CronModel model(&tables);
    QCOMPARE(model.supportedDragActions(), Qt::MoveAction);
    QVERIFY(!model.dropMimeData(nullptr, Qt::MoveAction, 1, 0, {}));
    model.dragTCommand(model.index(0, 0));
    QVERIFY(!model.dropMimeData(nullptr, Qt::CopyAction, 2, 0, {}));
    model.removeCommand(model.index(0, 0));
    QVERIFY(!model.dropMimeData(nullptr, Qt::MoveAction, 1, 0, {}));
}

QTEST_GUILESS_MAIN(TstCronModel)
#include "tst_cronmodel.moc"
