#include "GraphViewPage.h"

#include <QAbstractButton>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtGlobal>

#include <cmath>
#include <memory>

#include "ExampleI18n.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadDef.h"
#include "ShadGraphEdge.h"
#include "ShadGraphNode.h"
#include "ShadGraphView.h"
#include "ShadIconType.h"
#include "ShadLabel.h"
#include "ShadSegmented.h"
#include "ShadSwitch.h"

namespace
{
    constexpr int kGraphHeight = 420;
    constexpr int kStyleGraphHeight = 260;
    constexpr int kFastLatency = 50;
    constexpr int kSlowLatency = 150;
    constexpr qreal kBaseWeight = 0.7;
    constexpr qreal kWeightScale = 3.0;
    constexpr qreal kStyleColumn = 170.0;
    constexpr qreal kStyleRow = 90.0;

    const QString kGateway = QStringLiteral("gateway");

    ShadGraphNode* addHost(ShadGraphView* view, const QString& id, const QString& address, ShadIconType::IconName icon)
    {
        ShadGraphNode* node = view->addNode(id, id);
        node->setDescription(address);
        node->setIcon(icon);
        node->setColor(ShadThemeType::Secondary);
        return node;
    }

    void addLink(ShadGraphView* view, const QString& from, const QString& to, int latency)
    {
        ShadGraphEdge* edge = view->addEdge(from, to);
        edge->setLabel(QStringLiteral("%1 ms").arg(latency));
        edge->setColor(latency < kFastLatency ? ShadThemeType::Chart2 : (latency < kSlowLatency ? ShadThemeType::Chart3 : ShadThemeType::Chart5));
        edge->setWeight(kBaseWeight + std::log10(qreal(qMax(1, latency))) / kWeightScale);
    }

    void addNetwork(ShadGraphView* view)
    {
        view->beginUpdate();
        addHost(view, kGateway, QStringLiteral("10.0.0.1"), ShadIconType::Router)->setColor(ShadThemeType::Primary);
        addHost(view, QStringLiteral("shanghai"), QStringLiteral("10.0.0.2"), ShadIconType::Server);
        addHost(view, QStringLiteral("hongkong"), QStringLiteral("10.0.0.3"), ShadIconType::Server);
        addHost(view, QStringLiteral("guangzhou"), QStringLiteral("10.0.0.4"), ShadIconType::Server)->setBorderStyle(ShadGraphType::Dashed);
        addHost(view, QStringLiteral("laptop"), QStringLiteral("10.0.0.5"), ShadIconType::Laptop);
        addHost(view, QStringLiteral("frankfurt"), QStringLiteral("10.0.0.6"), ShadIconType::Cloud);
        addHost(view, QStringLiteral("tokyo"), QStringLiteral("10.0.0.7"), ShadIconType::Server);
        addLink(view, kGateway, QStringLiteral("shanghai"), 7);
        addLink(view, kGateway, QStringLiteral("hongkong"), 3);
        addLink(view, kGateway, QStringLiteral("guangzhou"), 7);
        addLink(view, kGateway, QStringLiteral("laptop"), 134);
        addLink(view, kGateway, QStringLiteral("frankfurt"), 306);
        addLink(view, kGateway, QStringLiteral("tokyo"), 48);
        addLink(view, QStringLiteral("shanghai"), QStringLiteral("hongkong"), 26);
        addLink(view, QStringLiteral("shanghai"), QStringLiteral("tokyo"), 38);
        addLink(view, QStringLiteral("hongkong"), QStringLiteral("tokyo"), 52);
        addLink(view, QStringLiteral("hongkong"), QStringLiteral("laptop"), 161);
        addLink(view, QStringLiteral("frankfurt"), QStringLiteral("laptop"), 95);
        addLink(view, QStringLiteral("tokyo"), QStringLiteral("frankfurt"), 240);
        view->setCenterNode(kGateway);
        view->endUpdate();
    }

    QStringList shortestPath(const ShadGraphView* view, const QString& from, const QString& to)
    {
        QHash<QString, QString> previous;
        QStringList queue{from};
        previous.insert(from, QString());
        for (qsizetype head = 0; head < queue.size() && !previous.contains(to); ++head)
        {
            const QString current = queue.at(head);
            const QList<ShadGraphEdge*> edges = view->edges();
            for (const ShadGraphEdge* edge : edges)
            {
                if (edge->getSourceId() != current && edge->getTargetId() != current)
                {
                    continue;
                }
                const QString next = edge->getSourceId() == current ? edge->getTargetId() : edge->getSourceId();
                if (!previous.contains(next))
                {
                    previous.insert(next, current);
                    queue.append(next);
                }
            }
        }
        QStringList path;
        if (!previous.contains(to))
        {
            return path;
        }
        for (QString current = to; !current.isEmpty(); current = previous.value(current))
        {
            path.prepend(current);
        }
        return path;
    }

    ShadGraphNode* addStyleNode(ShadGraphView* view, const QString& id, int column, int row, ShadIconType::IconName icon, ShadThemeType::ThemeColor color)
    {
        ShadGraphNode* node = view->addNode(id, id);
        node->setIcon(icon);
        node->setColor(color);
        node->setPosition(QPointF(column * kStyleColumn, row * kStyleRow));
        return node;
    }
} // namespace

GraphViewPage::GraphViewPage(QWidget* parent)
    : ExampleBasePage([] { return tr("关系图"); }, [] { return tr("ShadGraphView：节点连线图，支持自动布局、平移缩放、选中与路径高亮，适合展示网络拓扑、依赖关系与流程。"); }, parent)
{
    ShadCard* basicCard = addSection([] { return tr("基础用法"); }, [] { return tr("addNode 与 addEdge 添加节点和连线，setLayoutMode 切换力导向、径向与圆形布局；拖动空白处平移，滚轮缩放，拖动节点会固定它的位置，悬停时高亮相连的节点与连线"); });
    ShadGraphView* basicView = new ShadGraphView(this);
    basicView->setFixedHeight(kGraphHeight);
    addNetwork(basicView);
    ShadGraphNode* localNode = basicView->node(kGateway);
    ShadGraphNode* isolatedNode = basicView->node(QStringLiteral("guangzhou"));
    ExampleI18n::bind(basicView, [localNode, isolatedNode]()
    {
        localNode->setBadgeText(tr("本机"));
        isolatedNode->setToolTip(tr("只与 gateway 相连"));
    });
    ShadSegmented* layoutSwitch = new ShadSegmented(this);
    layoutSwitch->addItem(QString());
    layoutSwitch->addItem(QString());
    layoutSwitch->addItem(QString());
    layoutSwitch->setCurrentIndex(0);
    ExampleI18n::bind(layoutSwitch, [layoutSwitch]()
    {
        layoutSwitch->setItemText(0, tr("力导向"));
        layoutSwitch->setItemText(1, tr("径向"));
        layoutSwitch->setItemText(2, tr("圆形"));
    });
    connect(layoutSwitch, &ShadSegmented::currentIndexChanged, basicView, [basicView](int index) { basicView->setLayoutMode(index == 0 ? ShadGraphType::ForceDirected : (index == 1 ? ShadGraphType::Radial : ShadGraphType::Circular)); });
    ShadSwitch* labelSwitch = new ShadSwitch(this);
    labelSwitch->setChecked(true);
    ExampleI18n::bind(labelSwitch, [labelSwitch]() { labelSwitch->setText(tr("显示连线文字")); });
    connect(labelSwitch, &QAbstractButton::toggled, basicView, &ShadGraphView::setEdgeLabelsVisible);
    ShadLabel* basicStatus = new ShadLabel(this);
    basicStatus->setColorRole(ShadThemeType::MutedForeground);
    const std::shared_ptr<ExampleI18n::TextFunction> statusText = std::make_shared<ExampleI18n::TextFunction>([] { return tr("点击节点、连线或空白处"); });
    const auto showStatus = [basicStatus, statusText](ExampleI18n::TextFunction text)
    {
        *statusText = text;
        basicStatus->setText(text());
    };
    ExampleI18n::bind(basicStatus, [basicStatus, statusText]() { basicStatus->setText((*statusText)()); });
    connect(basicView, &ShadGraphView::nodeClicked, basicStatus, [showStatus](const QString& id) { showStatus([id] { return tr("点击了节点 %1").arg(id); }); });
    connect(basicView, &ShadGraphView::nodeDoubleClicked, basicStatus, [showStatus](const QString& id) { showStatus([id] { return tr("双击了节点 %1").arg(id); }); });
    connect(basicView, &ShadGraphView::edgeClicked, basicStatus, [showStatus](const QString& sourceId, const QString& targetId) { showStatus([sourceId, targetId] { return tr("点击了 %1 与 %2 之间的连线").arg(sourceId, targetId); }); });
    connect(basicView, &ShadGraphView::backgroundClicked, basicStatus, [showStatus]() { showStatus([] { return tr("点击了空白处"); }); });
    addRow(basicCard, {layoutSwitch, labelSwitch});
    addStretchItem(basicCard, basicView);
    addItem(basicCard, basicStatus);

    ShadCard* styleCard = addSection([] { return tr("样式"); }, [] { return tr("节点可以设置图标、颜色、徽章与虚线描边，连线可以设置颜色、线型、线宽与箭头；Manual 布局下节点的位置完全由 setPosition 决定"); });
    ShadGraphView* styleView = new ShadGraphView(this);
    styleView->setFixedHeight(kStyleGraphHeight);
    styleView->setLayoutMode(ShadGraphType::Manual);
    styleView->beginUpdate();
    addStyleNode(styleView, QStringLiteral("API"), 0, 0, ShadIconType::Globe, ShadThemeType::Primary);
    addStyleNode(styleView, QStringLiteral("Queue"), 1, 0, ShadIconType::None, ShadThemeType::Chart3)->setBadgeText(QStringLiteral("12"));
    addStyleNode(styleView, QStringLiteral("Worker"), 2, 0, ShadIconType::Server, ShadThemeType::Secondary);
    addStyleNode(styleView, QStringLiteral("Database"), 3, -1, ShadIconType::Database, ShadThemeType::Chart2);
    addStyleNode(styleView, QStringLiteral("Cache"), 3, 1, ShadIconType::HardDrive, ShadThemeType::Muted)->setBorderStyle(ShadGraphType::Dotted);
    ShadGraphEdge* requestEdge = styleView->addEdge(QStringLiteral("API"), QStringLiteral("Queue"));
    requestEdge->setDirected(true);
    requestEdge->setColor(ShadThemeType::Foreground);
    requestEdge->setWidth(2.0);
    ShadGraphEdge* consumeEdge = styleView->addEdge(QStringLiteral("Queue"), QStringLiteral("Worker"));
    consumeEdge->setDirected(true);
    consumeEdge->setColor(ShadThemeType::Chart3);
    ShadGraphEdge* writeEdge = styleView->addEdge(QStringLiteral("Worker"), QStringLiteral("Database"));
    writeEdge->setDirected(true);
    writeEdge->setColor(ShadThemeType::Chart2);
    writeEdge->setLabel(QStringLiteral("SQL"));
    ShadGraphEdge* cacheEdge = styleView->addEdge(QStringLiteral("Worker"), QStringLiteral("Cache"));
    cacheEdge->setStyle(ShadGraphType::Dashed);
    cacheEdge->setColor(ShadThemeType::MutedForeground);
    cacheEdge->setLabel(QStringLiteral("TTL 60s"));
    styleView->endUpdate();
    addStretchItem(styleCard, styleView);

    ShadCard* pathCard = addSection([] { return tr("路径高亮"); }, [] { return tr("setHighlightedPath 高亮一条路径，其余元素变淡；setPathAnimated(true) 让路径上的连线显示为沿路径方向流动的虚线。点击任意节点，高亮从 gateway 到它的最短路径"); });
    ShadGraphView* pathView = new ShadGraphView(this);
    pathView->setFixedHeight(kGraphHeight);
    pathView->setLayoutMode(ShadGraphType::Radial);
    pathView->setPathAnimated(true);
    addNetwork(pathView);
    pathView->setHighlightedPath(shortestPath(pathView, kGateway, QStringLiteral("frankfurt")));
    connect(pathView, &ShadGraphView::nodeClicked, pathView, [pathView](const QString& id) { pathView->setHighlightedPath(shortestPath(pathView, kGateway, id)); });
    ShadSwitch* flowSwitch = new ShadSwitch(this);
    flowSwitch->setChecked(true);
    ExampleI18n::bind(flowSwitch, [flowSwitch]() { flowSwitch->setText(tr("流动动画")); });
    connect(flowSwitch, &QAbstractButton::toggled, pathView, &ShadGraphView::setPathAnimated);
    ShadButton* clearPathButton = new ShadButton(this);
    clearPathButton->setVariant(ShadButtonType::Outline);
    clearPathButton->setButtonSize(ShadButtonType::Small);
    ExampleI18n::bind(clearPathButton, [clearPathButton]() { clearPathButton->setText(tr("清除高亮")); });
    connect(clearPathButton, &QAbstractButton::clicked, pathView, [pathView]()
    {
        pathView->setHighlightedPath(QStringList());
        pathView->setSelectedNode(QString());
    });
    addRow(pathCard, {flowSwitch, clearPathButton});
    addStretchItem(pathCard, pathView);

    ShadCard* updateCard = addSection([] { return tr("增量更新"); }, [] { return tr("beginUpdate 与 endUpdate 之间的修改合并成一次布局：已有节点保持位置，新节点出现在邻居附近，适合定时刷新的数据；relayout 重新计算全部未固定节点的位置"); });
    ShadGraphView* updateView = new ShadGraphView(this);
    updateView->setFixedHeight(kGraphHeight);
    addNetwork(updateView);
    const std::shared_ptr<QStringList> addedNodes = std::make_shared<QStringList>();
    const std::shared_ptr<int> nodeCounter = std::make_shared<int>(0);
    ShadButton* addNodeButton = new ShadButton(this);
    addNodeButton->setButtonSize(ShadButtonType::Small);
    ExampleI18n::bind(addNodeButton, [addNodeButton]() { addNodeButton->setText(tr("添加节点")); });
    ShadButton* removeNodeButton = new ShadButton(this);
    removeNodeButton->setVariant(ShadButtonType::Outline);
    removeNodeButton->setButtonSize(ShadButtonType::Small);
    ExampleI18n::bind(removeNodeButton, [removeNodeButton]() { removeNodeButton->setText(tr("移除节点")); });
    ShadButton* relayoutButton = new ShadButton(this);
    relayoutButton->setVariant(ShadButtonType::Outline);
    relayoutButton->setButtonSize(ShadButtonType::Small);
    ExampleI18n::bind(relayoutButton, [relayoutButton]() { relayoutButton->setText(tr("重新布局")); });
    connect(addNodeButton, &QAbstractButton::clicked, updateView, [updateView, addedNodes, nodeCounter]()
    {
        const QList<ShadGraphNode*> nodes = updateView->nodes();
        const QString id = QStringLiteral("node-%1").arg(++*nodeCounter);
        const QString neighbor = nodes.at(*nodeCounter % nodes.size())->getId();
        updateView->beginUpdate();
        addHost(updateView, id, QStringLiteral("10.0.1.%1").arg(*nodeCounter), ShadIconType::Monitor);
        addLink(updateView, id, neighbor, 20 + *nodeCounter * 15);
        updateView->endUpdate();
        addedNodes->append(id);
    });
    connect(removeNodeButton, &QAbstractButton::clicked, updateView, [updateView, addedNodes]()
    {
        if (!addedNodes->isEmpty())
        {
            updateView->removeNode(addedNodes->takeLast());
        }
    });
    connect(relayoutButton, &QAbstractButton::clicked, updateView, &ShadGraphView::relayout);
    addRow(updateCard, {addNodeButton, removeNodeButton, relayoutButton});
    addStretchItem(updateCard, updateView);
}

GraphViewPage::~GraphViewPage()
{
}
