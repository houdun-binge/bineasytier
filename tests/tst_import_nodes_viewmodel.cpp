/**
 * @file tst_import_nodes_viewmodel.cpp
 * @brief 导入节点 ViewModel 模块的单元测试。BinEasyTier 已移除公共节点数据源，
 *        测试内容：收藏节点加载、选中节点返回 URI 和公钥。
 */
#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include "core/favorite/FavoriteNodeImportExportService.h"
#include "sqlite_repository/DatabaseConnection.h"
#include "sqlite_repository/FavoriteNodeRepository.h"
#include "core/viewmodels/FavoriteNodeViewModel.h"
#include "core/viewmodels/nodes/ImportNodesViewModel.h"

class TestImportNodesViewModel : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_tempDir.isValid());
        m_db = std::make_unique<DatabaseConnection>(QDir(m_tempDir.path()).filePath(QStringLiteral("nodes.db")));
        QVERIFY(m_db->open());
        m_repository = new FavoriteNodeRepository(m_db->database(), this);
        m_service = new FavoriteNodeImportExportService(m_repository, this);
        m_favorites = new FavoriteNodeViewModel(m_repository, m_service, this);
    }

    void init()
    {
        QVERIFY(m_favorites);
        QVERIFY(m_favorites->clearAll());
    }

    /// 测试目标：验证 reload 仅加载收藏节点（无公共节点数据源），且 roleNames 正确
    void reload_loadsFavoriteNodesOnly()
    {
        // 准备测试数据：添加一个收藏节点
        QVERIFY(m_favorites->addNode(QStringLiteral("收藏A"), QStringLiteral("tcp://favorite.example.com:11010"),
                                     QStringLiteral("favorite-key")));

        ImportNodesViewModel model(m_favorites);
        QSignalSpy countSpy(&model, &ImportNodesViewModel::countChanged);

        model.reload();

        // 仅收藏节点 1 条
        QCOMPARE(model.count(), 1);
        QCOMPARE(countSpy.count(), 1);

        // 检查 roleNames 正确
        const QHash<int, QByteArray> roles = model.roleNames();
        QCOMPARE(roles.value(ImportNodesViewModel::NameRole), QByteArray("name"));
        QCOMPARE(roles.value(ImportNodesViewModel::UriRole), QByteArray("uri"));
        QCOMPARE(roles.value(ImportNodesViewModel::PublicKeyRole), QByteArray("publicKey"));
        QCOMPARE(roles.value(ImportNodesViewModel::CheckedRole), QByteArray("checked"));
        QCOMPARE(roles.value(ImportNodesViewModel::SectionRole), QByteArray("section"));

        // 检查收藏节点数据正确
        QCOMPARE(model.data(model.index(0, 0), ImportNodesViewModel::NameRole).toString(), QStringLiteral("收藏A"));
        QCOMPARE(model.data(model.index(0, 0), ImportNodesViewModel::UriRole).toString(), QStringLiteral("tcp://favorite.example.com:11010"));
        QCOMPARE(model.data(model.index(0, 0), ImportNodesViewModel::PublicKeyRole).toString(), QStringLiteral("favorite-key"));
        QCOMPARE(model.data(model.index(0, 0), ImportNodesViewModel::SectionRole).toString(), QStringLiteral("收藏节点"));
    }

    /// 测试目标：验证 selectedNodes 返回选中节点的 URI 和公钥
    void selectedNodes_returnsCheckedUriAndPublicKey()
    {
        // 准备测试数据：添加收藏节点
        QVERIFY(m_favorites->addNode(QStringLiteral("收藏A"), QStringLiteral("tcp://favorite.example.com:11010"),
                                     QStringLiteral("favorite-key")));

        ImportNodesViewModel model(m_favorites);
        model.reload();

        // 初始无选中节点
        QCOMPARE(model.selectedNodes().size(), 0);
        model.setChecked(0, true);

        const QVariantList selected = model.selectedNodes();
        // 检查选中 1 条节点
        QCOMPARE(selected.size(), 1);
        const QVariantMap node = selected.first().toMap();
        // 检查返回的 URI 和公钥正确
        QCOMPARE(node.value(QStringLiteral("uri")).toString(), QStringLiteral("tcp://favorite.example.com:11010"));
        QCOMPARE(node.value(QStringLiteral("publicKey")).toString(), QStringLiteral("favorite-key"));
    }

private:
    QTemporaryDir m_tempDir;
    std::unique_ptr<DatabaseConnection> m_db;
    FavoriteNodeRepository *m_repository = nullptr;
    FavoriteNodeImportExportService *m_service = nullptr;
    FavoriteNodeViewModel *m_favorites = nullptr;
};

QTEST_MAIN(TestImportNodesViewModel)
#include "tst_import_nodes_viewmodel.moc"
