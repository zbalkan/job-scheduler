#include "CronModel.h"
#include "CronView.h"
#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>
#include <QDebug>

class TracedModel : public CronModel
{
public:
    using CronModel::CronModel;
    mutable int invalidRequests = 0;
    mutable int nonzeroParentQueries = 0;
    QModelIndex index(int row, int column, const QModelIndex &p = {}) const override
    {
        const auto result = CronModel::index(row, column, p);
        if (result.isValid() && (column < 0 || column >= columnCount(p)
            || (p.isValid() && (p.column() != 0 || p.parent().isValid())))) {
            ++invalidRequests;
            qInfo() << "INVALID_INDEX_RETURNED" << row << column << p.row() << p.column();
        }
        return result;
    }
    int rowCount(const QModelIndex &p) const override
    {
        const int n = CronModel::rowCount(p);
        if (p.isValid() && p.column() != 0 && n > 0) {
            ++nonzeroParentQueries;
            qInfo() << "NONZERO_PARENT_ROWS" << p.row() << p.column() << n;
        }
        return n;
    }
};

class Impact : public QObject
{
    Q_OBJECT
private slots:
    void modelTester()
    {
        std::vector<std::unique_ptr<Crontab>> tables;
        for (int i = 0; i < 2; ++i) {
            tables.push_back(std::make_unique<Crontab>());
            tables.back()->setup(QStringLiteral("@daily echo existing\n"));
        }
        CronModel model(&tables);
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    }
    void actualView()
    {
        std::vector<std::unique_ptr<Crontab>> tables;
        for (int i = 0; i < 2; ++i) {
            tables.push_back(std::make_unique<Crontab>());
            tables.back()->setup(QStringLiteral("@daily echo existing\n"));
        }
        TracedModel model(&tables);
        CronView view(&model);
        view.resize(800, 400);
        view.show();
        view.resetView();
        QCoreApplication::processEvents();
        const auto root = model.index(1, 0);
        view.collapse(root);
        view.expand(root);
        QCoreApplication::processEvents();
        const auto cell = model.index(1, 1);
        const auto rect = view.visualRect(cell);
        QVERIFY(rect.isValid());
        QTest::mouseClick(view.viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
        QCoreApplication::processEvents();
        qInfo() << "CLICK_CURRENT" << view.currentIndex().row() << view.currentIndex().column();
        QCOMPARE(view.currentIndex(), cell);
        QSignalSpy spy(&model, &CronModel::rowsInserted);
        view.newTCommand();
        QCoreApplication::processEvents();
        QCOMPARE(tables[1]->getTCommands().size(), size_t(2));
        QCOMPARE(spy.count(), 1);
        const auto notifiedParent = spy.at(0).at(0).value<QModelIndex>();
        qInfo() << "INSERT_NOTIFICATION_PARENT" << notifiedParent.row() << notifiedParent.column();
        qInfo() << "VIEW_TRACE" << model.invalidRequests << model.nonzeroParentQueries;
        const auto inserted = model.index(0, 0, root);
        qInfo() << "INSERT_VISIBLE" << view.visualRect(inserted).isValid()
                << "EXISTING_VISIBLE" << view.visualRect(model.index(1, 0, root)).isValid()
                << "CURRENT_MATCH" << (view.currentIndex() == inserted);
        QVERIFY(view.visualRect(inserted).isValid());
        QVERIFY(view.visualRect(model.index(1, 0, root)).isValid());
        QCOMPARE(view.currentIndex(), inserted);
        QCOMPARE(notifiedParent, root);
    }
};
QTEST_MAIN(Impact)
#include "tst_cronimpact.moc"
