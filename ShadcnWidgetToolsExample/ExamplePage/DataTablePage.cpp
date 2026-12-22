#include "DataTablePage.h"

#include <QAction>
#include <QClipboard>
#include <QColor>
#include <QDate>
#include <QFileDialog>
#include <QFont>
#include <QGuiApplication>
#include <QLatin1Char>
#include <QList>
#include <QLocale>
#include <QPainter>
#include <QPixmap>
#include <QSize>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QString>
#include <QStringList>
#include <QObject>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>
#include <QtCore/qnamespace.h>
#include <QtGlobal>

#include <algorithm>
#include <memory>

#include "ExampleI18n.h"
#include "ShadButton.h"
#include "ShadCard.h"
#include "ShadDataTable.h"
#include "ShadDef.h"
#include "ShadDropdownMenu.h"
#include "ShadIconType.h"
#include "ShadLabel.h"
#include "ShadTable.h"

namespace
{
    // 一条付款记录，对应 shadcn Data Table 示例中的 Payment
    struct Payment
    {
        QString id;
        double amount;
        QString status;
        QString email;
    };

    // 源模型的列
    enum PaymentColumn
    {
        StatusColumn = 0,
        EmailColumn,
        AmountColumn,
    };

    // 排序使用 Qt::UserRole：邮箱按小写排序，金额按数值排序
    constexpr int kSortRole = Qt::UserRole;
    // 付款 ID 不显示，保存在第一列的 Qt::UserRole + 1 中
    constexpr int kPaymentIdRole = Qt::UserRole + 1;
    // 生成头像的边长，表格中按 32px 缩放
    constexpr int kAvatarImageSize = 96;

    // 示例头像：没有使用网络图片，纯色背景上写姓名的第一个字
    QPixmap createAvatar(const QString& name, const QColor& color)
    {
        QPixmap avatar(kAvatarImageSize, kAvatarImageSize);
        avatar.fill(color);
        QPainter painter(&avatar);
        painter.setRenderHint(QPainter::TextAntialiasing, true);
        QFont font = painter.font();
        font.setPixelSize(kAvatarImageSize / 2);
        font.setWeight(QFont::Medium);
        painter.setFont(font);
        painter.setPen(QColor(Qt::white));
        painter.drawText(avatar.rect(), Qt::AlignCenter, name.left(1));
        return avatar;
    }

    // 行操作菜单中的操作类型
    enum class RowAction
    {
        None,
        CopyId,
        ViewCustomer,
        ViewDetails,
    };

    // 最近一次行操作；detail 为付款 ID 或邮箱，不随语言变化
    struct LastRowAction
    {
        RowAction action{RowAction::None};
        QString detail;
    };

    enum OrderColumn
    {
        OrderIdColumn = 0,
        CustomerColumn,
        CategoryColumn,
        OrderAmountColumn,
        OrderDateColumn,
        OrderColumnCount,
    };

    constexpr int kOrderCount = 36;
    constexpr int kServerRowCount = 200;
    constexpr int kServerPageSize = 5;

    QStandardItem* createOrderItem(const QString& text, const QVariant& sortValue)
    {
        QStandardItem* item = new QStandardItem(text);
        item->setData(sortValue, kSortRole);
        return item;
    }

    QStandardItemModel* createOrderModel(QObject* parent)
    {
        const QStringList customers = {QStringLiteral("Olivia Martin"), QStringLiteral("Jackson Lee"), QStringLiteral("Isabella Nguyen"), QStringLiteral("William Kim"), QStringLiteral("Sofia Davis")};
        const QStringList categories = {QStringLiteral("Hardware"), QStringLiteral("Software"), QStringLiteral("Service"), QStringLiteral("Training")};
        const QLocale usLocale(QLocale::English, QLocale::UnitedStates);
        const QDate firstDate(2026, 1, 5);
        QStandardItemModel* model = new QStandardItemModel(0, OrderColumnCount, parent);
        model->setHorizontalHeaderLabels({QStringLiteral("Order"), QStringLiteral("Customer"), QStringLiteral("Category"), QStringLiteral("Amount"), QStringLiteral("Date")});
        for (int row = 0; row < kOrderCount; ++row)
        {
            const QString id = QStringLiteral("ORD-%1").arg(1001 + row);
            const QString customer = customers.at(row * 3 % customers.size());
            const QString category = categories.at(row * 7 % categories.size());
            const double amount = 50 + row * 137 % 900;
            const QDate date = firstDate.addDays(row * 9);
            model->appendRow({createOrderItem(id, id), createOrderItem(customer, customer), createOrderItem(category, category), createOrderItem(usLocale.toCurrencyString(amount, QStringLiteral("$")), amount), createOrderItem(date.toString(Qt::ISODate), date)});
        }
        return model;
    }

    // path 为空时没有导出过
    struct LastExport
    {
        QString path;
        bool isSucceeded{false};
    };

    struct ServerRecord
    {
        QString name;
        int score;
    };
} // namespace

DataTablePage::DataTablePage(QWidget* parent)
    : ExampleBasePage([] { return tr("数据表格"); }, [] { return tr("ShadDataTable：基于 ShadTable 的数据表格，支持筛选、排序、行选择与分页。"); }, parent)
{
    const QList<Payment> payments = {
        {QStringLiteral("m5gr84i9"), 316, QStringLiteral("success"), QStringLiteral("ken99@example.com")},
        {QStringLiteral("3u1reuv4"), 242, QStringLiteral("success"), QStringLiteral("Abe45@example.com")},
        {QStringLiteral("derv1ws0"), 837, QStringLiteral("processing"), QStringLiteral("Monserrat44@example.com")},
        {QStringLiteral("5kma53ae"), 874, QStringLiteral("success"), QStringLiteral("Silas22@example.com")},
        {QStringLiteral("bhqecj4p"), 721, QStringLiteral("failed"), QStringLiteral("carmella@example.com")},
        {QStringLiteral("p9xk2l7d"), 129, QStringLiteral("pending"), QStringLiteral("olivia.martin@example.com")},
        {QStringLiteral("a7ty3mq1"), 560, QStringLiteral("success"), QStringLiteral("jackson.lee@example.com")},
        {QStringLiteral("c2nv8bz5"), 45, QStringLiteral("failed"), QStringLiteral("isabella.nguyen@example.com")},
        {QStringLiteral("q8we4rt6"), 999, QStringLiteral("processing"), QStringLiteral("william.kim@example.com")},
        {QStringLiteral("z1lo9pm3"), 380, QStringLiteral("success"), QStringLiteral("sofia.davis@example.com")},
        {QStringLiteral("h6jk2nb8"), 215, QStringLiteral("pending"), QStringLiteral("liam.johnson@example.com")},
        {QStringLiteral("t4ys7vc0"), 672, QStringLiteral("success"), QStringLiteral("emma.brown@example.com")},
        {QStringLiteral("e3ui5op2"), 88, QStringLiteral("failed"), QStringLiteral("noah.wilson@example.com")},
        {QStringLiteral("r7df1gh4"), 431, QStringLiteral("processing"), QStringLiteral("ava.taylor@example.com")},
        {QStringLiteral("y5bn3mk9"), 750, QStringLiteral("success"), QStringLiteral("lucas.anderson@example.com")},
        {QStringLiteral("u2cx6za1"), 199, QStringLiteral("pending"), QStringLiteral("mia.thomas@example.com")},
        {QStringLiteral("i9qw8er3"), 523, QStringLiteral("success"), QStringLiteral("ethan.moore@example.com")},
        {QStringLiteral("o4as2df6"), 64, QStringLiteral("failed"), QStringLiteral("amelia.jackson@example.com")},
        {QStringLiteral("k8gh5jl2"), 915, QStringLiteral("success"), QStringLiteral("logan.white@example.com")},
        {QStringLiteral("n1vb7cx4"), 307, QStringLiteral("processing"), QStringLiteral("harper.harris@example.com")},
        {QStringLiteral("w6er9ty1"), 482, QStringLiteral("success"), QStringLiteral("elijah.clark@example.com")},
        {QStringLiteral("s3df8gh5"), 156, QStringLiteral("pending"), QStringLiteral("evelyn.lewis@example.com")},
    };

    QStandardItemModel* paymentModel = new QStandardItemModel(0, 3, this);
    paymentModel->setHorizontalHeaderLabels({QStringLiteral("Status"), QStringLiteral("Email"), QStringLiteral("Amount")});
    // 金额列表头与单元格右对齐
    paymentModel->setHeaderData(AmountColumn, Qt::Horizontal, static_cast<int>(Qt::AlignRight | Qt::AlignVCenter), Qt::TextAlignmentRole);
    const QLocale usLocale(QLocale::English, QLocale::UnitedStates);
    QFont mediumFont;
    mediumFont.setWeight(QFont::Medium);
    for (const Payment& payment : payments)
    {
        // 状态首字母大写
        QString statusText = payment.status;
        statusText[0] = statusText.at(0).toUpper();
        QStandardItem* statusItem = new QStandardItem(statusText);
        statusItem->setData(payment.status, kSortRole);
        statusItem->setData(payment.id, kPaymentIdRole);
        QStandardItem* emailItem = new QStandardItem(payment.email);
        emailItem->setData(payment.email.toLower(), kSortRole);
        // 金额按 en-US 货币格式显示，右对齐并加粗
        QStandardItem* amountItem = new QStandardItem(usLocale.toCurrencyString(payment.amount, QStringLiteral("$")));
        amountItem->setData(payment.amount, kSortRole);
        amountItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        amountItem->setFont(mediumFont);
        paymentModel->appendRow({statusItem, emailItem, amountItem});
    }

    ShadCard* tableCard = addSection([] { return tr("付款记录"); }, [] { return tr("支持筛选、排序、列显示、行选择、分页、调整列宽与选中单元格复制"); });
    ShadDataTable* dataTable = new ShadDataTable(this);
    dataTable->setSourceModel(paymentModel);
    dataTable->setTextSelectable(true);
    dataTable->setFilterColumn(EmailColumn);
    dataTable->setFilterPlaceholderText(QStringLiteral("Filter emails..."));
    dataTable->setSortRole(kSortRole);
    dataTable->setColumnSortable(EmailColumn, true);
    dataTable->setColumnSortable(AmountColumn, true);
    dataTable->setColumnHideable(StatusColumn, true);
    dataTable->setColumnHideable(EmailColumn, true);
    dataTable->setColumnHideable(AmountColumn, true);
    dataTable->setSelectionEnabled(true);

    // 最近一次行操作，切换语言时据此重新生成提示文字
    ShadLabel* actionLabel = new ShadLabel(this);
    actionLabel->setColorRole(ShadThemeType::MutedForeground);
    const std::shared_ptr<LastRowAction> lastAction = std::make_shared<LastRowAction>();
    const auto updateActionLabel = [actionLabel, lastAction]()
    {
        switch (lastAction->action)
        {
            case RowAction::CopyId:
                actionLabel->setText(tr("最近操作: 已复制付款 ID %1").arg(lastAction->detail));
                break;
            case RowAction::ViewCustomer:
                actionLabel->setText(tr("最近操作: %1 %2").arg(tr("查看客户"), lastAction->detail));
                break;
            case RowAction::ViewDetails:
                actionLabel->setText(tr("最近操作: %1 %2").arg(tr("查看付款详情"), lastAction->detail));
                break;
            case RowAction::None:
                actionLabel->setText(tr("最近操作: 无"));
                break;
        }
    };
    ExampleI18n::bind(actionLabel, updateActionLabel);
    const auto recordRowAction = [dataTable, paymentModel, lastAction, updateActionLabel](RowAction action)
    {
        const int row = dataTable->getActionRow();
        if (row < 0)
        {
            return;
        }
        if (action == RowAction::CopyId)
        {
            const QString paymentId = paymentModel->item(row, StatusColumn)->data(kPaymentIdRole).toString();
            QGuiApplication::clipboard()->setText(paymentId);
            lastAction->detail = paymentId;
        }
        else
        {
            lastAction->detail = paymentModel->item(row, EmailColumn)->text();
        }
        lastAction->action = action;
        updateActionLabel();
    };

    // 行操作菜单，对应示例中的 Actions / Copy payment ID / View customer / View payment details
    ShadDropdownMenu* actionMenu = new ShadDropdownMenu(this);
    const int actionLabelIndex = actionMenu->addLabel(QString());
    QAction* copyAction = actionMenu->addItem(QString());
    actionMenu->addSeparator();
    QAction* customerAction = actionMenu->addItem(QString());
    QAction* detailsAction = actionMenu->addItem(QString());
    ExampleI18n::bind(actionMenu, [actionMenu, actionLabelIndex, copyAction, customerAction, detailsAction]()
    {
        actionMenu->setLabelText(actionLabelIndex, tr("操作"));
        copyAction->setText(tr("复制付款 ID"));
        customerAction->setText(tr("查看客户"));
        detailsAction->setText(tr("查看付款详情"));
    });
    connect(copyAction, &QAction::triggered, actionLabel, [recordRowAction]() { recordRowAction(RowAction::CopyId); });
    connect(customerAction, &QAction::triggered, actionLabel, [recordRowAction]() { recordRowAction(RowAction::ViewCustomer); });
    connect(detailsAction, &QAction::triggered, actionLabel, [recordRowAction]() { recordRowAction(RowAction::ViewDetails); });
    dataTable->setRowActionMenu(actionMenu);

    // 拖动过的列恢复为自动宽度
    ShadButton* resetWidthButton = new ShadButton(QString(), ShadButtonType::Outline, this);
    ExampleI18n::bind(resetWidthButton, [resetWidthButton]() { resetWidthButton->setText(tr("重置列宽")); });
    resetWidthButton->setButtonSize(ShadButtonType::Small);
    resetWidthButton->setShadIcon(ShadIconType::RotateCcw);
    connect(resetWidthButton, &ShadButton::clicked, dataTable, &ShadDataTable::resetColumnWidths);

    tableCard->contentLayout()->addWidget(dataTable);
    addRow(tableCard, {resetWidthButton, actionLabel});

    // 头像列：32px 圆形头像 + 姓名，第二行为邮箱
    struct Member
    {
        ExampleI18n::TextFunction name;
        QString email;
        ExampleI18n::TextFunction role;
        QColor color;
    };
    const QList<Member> members = {
        {[] { return tr("陈娜"); }, QStringLiteral("chen.na@example.com"), [] { return tr("设计"); }, QColor(0x3B, 0x82, 0xF6)},
        {[] { return tr("李瑞"); }, QStringLiteral("li.rui@example.com"), [] { return tr("前端"); }, QColor(0xEC, 0x48, 0x99)},
        {[] { return tr("王悦"); }, QStringLiteral("wang.yue@example.com"), [] { return tr("后端"); }, QColor(0x22, 0xC5, 0x5E)},
        {[] { return tr("张一"); }, QStringLiteral("zhang.yi@example.com"), [] { return tr("产品"); }, QColor(0xF9, 0x73, 0x16)},
        {[] { return tr("刘洋"); }, QStringLiteral("liu.yang@example.com"), [] { return tr("测试"); }, QColor(0x8B, 0x5C, 0xF6)},
        {[] { return tr("赵敏"); }, QStringLiteral("zhao.min@example.com"), [] { return tr("运营"); }, QColor(0x14, 0xB8, 0xA6)},
        {[] { return tr("孙磊"); }, QString(), [] { return tr("实习"); }, QColor()},
    };
    QStandardItemModel* memberModel = new QStandardItemModel(0, 2, this);
    for (const Member& member : members)
    {
        QStandardItem* memberItem = new QStandardItem();
        if (!member.email.isEmpty())
        {
            memberItem->setData(member.email, ShadTable::DescriptionRole);
        }
        memberModel->appendRow({memberItem, new QStandardItem()});
    }
    // 按源模型行号原地更新姓名、角色与头像，排序、筛选、分页与选中状态保留
    ExampleI18n::bind(memberModel, [memberModel, members]()
    {
        memberModel->setHeaderData(0, Qt::Horizontal, tr("成员"));
        memberModel->setHeaderData(1, Qt::Horizontal, tr("角色"));
        for (int row = 0; row < members.size(); ++row)
        {
            const Member& member = members.at(row);
            const QString name = member.name();
            const QString role = member.role();
            QStandardItem* memberItem = memberModel->item(row, 0);
            memberItem->setText(name);
            memberItem->setData(name, kSortRole);
            // 最后一位成员没有头像，显示占位块
            if (member.color.isValid())
            {
                memberItem->setData(createAvatar(name, member.color), Qt::DecorationRole);
            }
            QStandardItem* roleItem = memberModel->item(row, 1);
            roleItem->setText(role);
            roleItem->setData(role, kSortRole);
        }
    });
    ShadCard* avatarCard = addSection([] { return tr("头像列"); }, [] { return tr("setColumnImage 设为圆形头像，DescriptionRole 显示第二行"); });
    ShadDataTable* memberTable = new ShadDataTable(this);
    memberTable->setSourceModel(memberModel);
    memberTable->setFilterColumn(0);
    ExampleI18n::bind(memberTable, [memberTable]() { memberTable->setFilterPlaceholderText(tr("筛选成员...")); });
    memberTable->setSortRole(kSortRole);
    memberTable->setColumnSortable(0, true);
    memberTable->setColumnImage(0, QSize(32, 32), ShadTableType::Circle);
    memberTable->setPageSize(5);
    avatarCard->contentLayout()->addWidget(memberTable);

    QStandardItemModel* orderModel = createOrderModel(this);
    ShadCard* filterCard = addSection([] { return tr("按列筛选与导出"); }, [] { return tr("点击表头的漏斗按钮设置条件，各列条件同时生效；导出筛选后的全部页"); });
    ShadDataTable* orderTable = new ShadDataTable(this);
    orderTable->setSourceModel(orderModel);
    orderTable->setSortRole(kSortRole);
    orderTable->setColumnFilterType(CustomerColumn, ShadTableType::TextFilter);
    orderTable->setColumnFilterType(CategoryColumn, ShadTableType::SelectFilter);
    orderTable->setColumnFilterType(OrderAmountColumn, ShadTableType::NumberFilter);
    orderTable->setColumnFilterType(OrderDateColumn, ShadTableType::DateFilter);
    orderTable->setColumnSortable(OrderAmountColumn, true);
    orderTable->setColumnSortable(OrderDateColumn, true);
    orderTable->setPageSize(5);
    ShadLabel* exportLabel = new ShadLabel(this);
    exportLabel->setColorRole(ShadThemeType::MutedForeground);
    const std::shared_ptr<LastExport> lastExport = std::make_shared<LastExport>();
    const auto updateExportLabel = [exportLabel, lastExport]()
    {
        if (!lastExport->path.isEmpty())
        {
            exportLabel->setText(lastExport->isSucceeded ? tr("已导出到 %1").arg(lastExport->path) : tr("导出失败: 无法写入 %1").arg(lastExport->path));
        }
    };
    ExampleI18n::bind(exportLabel, updateExportLabel);
    ShadButton* exportButton = new ShadButton(QString(), ShadButtonType::Outline, this);
    ExampleI18n::bind(exportButton, [exportButton]() { exportButton->setText(tr("导出 CSV")); });
    exportButton->setButtonSize(ShadButtonType::Small);
    exportButton->setShadIcon(ShadIconType::Download);
    connect(exportButton, &ShadButton::clicked, orderTable, [this, orderTable, lastExport, updateExportLabel]()
    {
        const QString path = QFileDialog::getSaveFileName(this, tr("导出 CSV"), QStringLiteral("orders.csv"), QStringLiteral("CSV (*.csv)"));
        if (path.isEmpty())
        {
            return;
        }
        lastExport->path = path;
        lastExport->isSucceeded = orderTable->exportCsv(path);
        updateExportLabel();
    });
    filterCard->contentLayout()->addWidget(orderTable);
    addRow(filterCard, {exportButton, exportLabel});

    const QStringList months = {QStringLiteral("Jan"), QStringLiteral("Feb"), QStringLiteral("Mar"), QStringLiteral("Apr"), QStringLiteral("May"), QStringLiteral("Jun"), QStringLiteral("Jul"), QStringLiteral("Aug"), QStringLiteral("Sep"), QStringLiteral("Oct"), QStringLiteral("Nov"), QStringLiteral("Dec")};
    const QStringList products = {QStringLiteral("Desktop"), QStringLiteral("Laptop"), QStringLiteral("Monitor"), QStringLiteral("Keyboard"), QStringLiteral("Headset")};
    const int totalColumn = int(months.size()) + 1;
    ShadCard* pinnedCard = addSection([] { return tr("固定列"); }, [] { return tr("横向滚动时第一列与最后一列保持可见"); });
    ShadDataTable* salesTable = new ShadDataTable(this);
    salesTable->setHeaderLabels(QStringList{QStringLiteral("Product")} + months + QStringList{QStringLiteral("Total")});
    for (int row = 0; row < products.size(); ++row)
    {
        QStringList texts = {products.at(row)};
        int total = 0;
        for (int month = 0; month < months.size(); ++month)
        {
            const int sales = 1200 + (row * 531 + month * 277) % 3800;
            total += sales;
            texts.append(QString::number(sales));
        }
        texts.append(QString::number(total));
        salesTable->addRow(texts);
    }
    for (int column = 1; column < totalColumn; ++column)
    {
        salesTable->setColumnFixedWidth(column, 96);
    }
    salesTable->setColumnPinned(0, ShadTableType::PinnedStart);
    salesTable->setColumnPinned(totalColumn, ShadTableType::PinnedEnd);
    salesTable->setTextSelectable(true);
    pinnedCard->contentLayout()->addWidget(salesTable);

    // 用内存中的数据模拟服务端
    QList<ServerRecord> records;
    for (int row = 0; row < kServerRowCount; ++row)
    {
        records.append(ServerRecord{QStringLiteral("user%1").arg(row + 1, 3, 10, QLatin1Char('0')), row * 37 % 101});
    }
    ShadCard* serverCard = addSection([] { return tr("服务端分页"); }, [] { return tr("源模型只保存当前页，翻页、排序或筛选后由 queryChanged 重新查询，共 200 行"); });
    QStandardItemModel* pageModel = new QStandardItemModel(0, 2, this);
    pageModel->setHorizontalHeaderLabels({QStringLiteral("User"), QStringLiteral("Score")});
    ShadDataTable* serverTable = new ShadDataTable(this);
    serverTable->setSourceModel(pageModel);
    serverTable->setPageSize(kServerPageSize);
    serverTable->setFilterColumn(0);
    serverTable->setFilterPlaceholderText(QStringLiteral("Filter users..."));
    serverTable->setColumnSortable(0, true);
    serverTable->setColumnSortable(1, true);
    serverTable->setColumnFilterType(1, ShadTableType::NumberFilter);
    serverTable->setManualPagination(true);
    const auto loadPage = [serverTable, pageModel, records]()
    {
        const QString filterText = serverTable->getFilterText();
        const QVariant minimum = serverTable->getColumnFilterMinimum(1);
        const QVariant maximum = serverTable->getColumnFilterMaximum(1);
        QList<ServerRecord> matched;
        for (const ServerRecord& record : records)
        {
            const bool isInRange = (!minimum.isValid() || record.score >= minimum.toDouble()) && (!maximum.isValid() || record.score <= maximum.toDouble());
            if (isInRange && record.name.contains(filterText, Qt::CaseInsensitive))
            {
                matched.append(record);
            }
        }
        const int sortColumn = serverTable->getSortColumn();
        if (sortColumn >= 0)
        {
            const bool isAscending = serverTable->getSortOrder() == Qt::AscendingOrder;
            std::stable_sort(matched.begin(), matched.end(), [sortColumn, isAscending](const ServerRecord& first, const ServerRecord& second)
            {
                const ServerRecord& lower = isAscending ? first : second;
                const ServerRecord& upper = isAscending ? second : first;
                return sortColumn == 0 ? lower.name < upper.name : lower.score < upper.score;
            });
        }
        serverTable->setTotalRowCount(int(matched.size()));
        pageModel->removeRows(0, pageModel->rowCount());
        const int start = serverTable->getPageIndex() * serverTable->getPageSize();
        const int end = qMin(int(matched.size()), start + serverTable->getPageSize());
        for (int row = start; row < end; ++row)
        {
            pageModel->appendRow({new QStandardItem(matched.at(row).name), new QStandardItem(QString::number(matched.at(row).score))});
        }
    };
    connect(serverTable, &ShadDataTable::queryChanged, pageModel, loadPage);
    loadPage();
    serverCard->contentLayout()->addWidget(serverTable);

    ShadCard* detailCard = addSection([] { return tr("行展开"); }, [] { return tr("点击左侧箭头显示订单说明"); });
    ShadDataTable* detailTable = new ShadDataTable(this);
    detailTable->setSourceModel(orderModel);
    detailTable->setSortRole(kSortRole);
    detailTable->setColumnSortable(OrderAmountColumn, true);
    detailTable->setPageSize(5);
    detailTable->setRowDetailFactory([orderModel](int row) -> QWidget*
    {
        const QString id = orderModel->item(row, OrderIdColumn)->text();
        const QString customer = orderModel->item(row, CustomerColumn)->text();
        const QString amount = orderModel->item(row, OrderAmountColumn)->text();
        QWidget* detail = new QWidget();
        QVBoxLayout* detailLayout = new QVBoxLayout(detail);
        detailLayout->setContentsMargins(40, 12, 16, 12);
        ShadLabel* detailLabel = new ShadLabel(detail);
        detailLabel->setColorRole(ShadThemeType::MutedForeground);
        detailLabel->setWordWrap(true);
        ExampleI18n::bind(detailLabel, [detailLabel, id, customer, amount]() { detailLabel->setText(tr("订单 %1 由 %2 提交，金额 %3").arg(id, customer, amount)); });
        detailLayout->addWidget(detailLabel);
        return detail;
    });
    detailTable->setRowExpanded(0, true);
    detailCard->contentLayout()->addWidget(detailTable);
}

DataTablePage::~DataTablePage()
{
}
