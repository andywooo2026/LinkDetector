#include "mainwindow.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QTableWidget>
#include <QTextEdit>
#include <QHeaderView>
#include <QGroupBox>
#include <QSplitter>
#include <QAbstractItemView>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QMessageBox>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QTextCodec>
#include <QStringList>
#include <QStandardPaths>
#include <QDir>
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QStringConverter>
#endif

MainWindow::MainWindow(QWidget* parent)
	: QMainWindow(parent)
{
	auto* central = new QWidget(this);
	setCentralWidget(central);
	auto* mainLayout = new QVBoxLayout(central);

	// ---- 顶部：地址输入 + 按钮 ----
	auto* topLayout = new QHBoxLayout();
	auto* urlLabel = new QLabel(tr("网页地址:"));
	m_urlEdit = new QLineEdit();
	m_urlEdit->setPlaceholderText(tr("例如: https://www.example.com 或 www.example.com"));
	m_fetchButton = new QPushButton(tr("获取链接"));
	topLayout->addWidget(urlLabel);
	topLayout->addWidget(m_urlEdit, 1);
	topLayout->addWidget(m_fetchButton);
	mainLayout->addLayout(topLayout);

	// ---- 新增：Body内链检查输入 + 按钮 + 结果文本框 ----
	auto* checkLayout = new QHBoxLayout();
	auto* checkLabel = new QLabel(tr("检查内链:"));
	m_checkEdit = new QLineEdit();
	m_checkEdit->setPlaceholderText(tr("输入要检查的网址部分（例如: /data-recovery 或 product）"));
	m_checkButton = new QPushButton(tr("检查"));
	checkLayout->addWidget(checkLabel);
	checkLayout->addWidget(m_checkEdit, 1);
	checkLayout->addWidget(m_checkButton);
	mainLayout->addLayout(checkLayout);

	m_checkResultEdit = new QTextEdit();
	m_checkResultEdit->setReadOnly(true);
	m_checkResultEdit->setMaximumHeight(90); // 限制高度，避免挤占下方表格空间
	m_checkResultEdit->setPlaceholderText(tr("检查结果将显示在这里..."));
	mainLayout->addWidget(m_checkResultEdit);

	m_statusLabel = new QLabel(tr("请输入网页地址后点击“获取链接”"));
	mainLayout->addWidget(m_statusLabel);

	// ---- 中间：内部链接 / 外部链接 两个表格 ----
	auto* splitter = new QSplitter(Qt::Horizontal);

	auto* internalGroup = new QGroupBox(tr("内部链接 (0)"));
	internalGroup->setObjectName("internalGroup");
	auto* internalLayout = new QVBoxLayout(internalGroup);
	m_internalTable = new QTableWidget(0, 3);
	m_internalTable->setHorizontalHeaderLabels({ tr("分类"), tr("锚文本"), tr("链接地址") });
	m_internalTable->horizontalHeader()->setStretchLastSection(true);
	m_internalTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_internalTable->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_internalTable->setSortingEnabled(true);
	internalLayout->addWidget(m_internalTable);
	splitter->addWidget(internalGroup);

	auto* externalGroup = new QGroupBox(tr("外部链接 (0)"));
	externalGroup->setObjectName("externalGroup");
	auto* externalLayout = new QVBoxLayout(externalGroup);
	m_externalTable = new QTableWidget(0, 3);
	m_externalTable->setHorizontalHeaderLabels({ tr("分类"), tr("锚文本"), tr("链接地址") });
	m_externalTable->horizontalHeader()->setStretchLastSection(true);
	m_externalTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_externalTable->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_externalTable->setSortingEnabled(true);
	externalLayout->addWidget(m_externalTable);
	splitter->addWidget(externalGroup);

	mainLayout->addWidget(splitter, 1);

	// ---- 底部右下角：导出按钮 ----
	auto* bottomLayout = new QHBoxLayout();
	m_exportButton = new QPushButton(tr("导出到TXT"));
	m_exportCsvButton = new QPushButton(tr("导出到CSV"));
	m_exportButton->setEnabled(false);
	m_exportCsvButton->setEnabled(false);

	bottomLayout->addStretch();
	bottomLayout->addWidget(m_exportButton);
	bottomLayout->addWidget(m_exportCsvButton);
	mainLayout->addLayout(bottomLayout);

	m_manager = new QNetworkAccessManager(this);

	connect(m_fetchButton, &QPushButton::clicked, this, &MainWindow::onFetchClicked);
	connect(m_urlEdit, &QLineEdit::returnPressed, this, &MainWindow::onFetchClicked);
	connect(m_checkButton, &QPushButton::clicked, this, &MainWindow::onCheckClicked);
	connect(m_checkEdit, &QLineEdit::returnPressed, this, &MainWindow::onCheckClicked);
	connect(m_manager, &QNetworkAccessManager::finished, this, &MainWindow::onReplyFinished);
	connect(m_exportButton, &QPushButton::clicked, this, &MainWindow::onExportClicked);
	connect(m_exportCsvButton, &QPushButton::clicked, this, &MainWindow::onExportCsvClicked);
}

void MainWindow::onFetchClicked()
{
	QString input = m_urlEdit->text().trimmed();
	if (input.isEmpty()) {
		QMessageBox::warning(this, tr("提示"), tr("请输入网页地址"));
		return;
	}
	if (!input.contains("://")) {
		input.prepend("https://");
	}

	QUrl url(input);
	if (!url.isValid() || url.host().isEmpty()) {
		QMessageBox::warning(this, tr("提示"), tr("网页地址无效"));
		return;
	}

	m_baseUrl = url;
	m_internalLinks.clear();
	m_externalLinks.clear();
	m_internalTable->setRowCount(0);
	m_externalTable->setRowCount(0);
	m_checkResultEdit->clear();
	m_exportButton->setEnabled(false);
	m_exportCsvButton->setEnabled(false);

	m_statusLabel->setText(tr("正在获取网页内容..."));
	m_fetchButton->setEnabled(false);

	QNetworkRequest request(url);
	request.setHeader(QNetworkRequest::UserAgentHeader,
		QStringLiteral("Mozilla/5.0 (Windows NT 10.0; Win64; x64) "
			"AppleWebKit/537.36 (KHTML, like Gecko) "
			"Chrome/124.0 Safari/537.36"));
	request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);

	m_manager->get(request);
}

void MainWindow::onCheckClicked()
{
	QString targetPart = m_checkEdit->text().trimmed();
	if (targetPart.isEmpty()) {
		QMessageBox::warning(this, tr("提示"), tr("请输入要检查的网址部分"));
		return;
	}

	if (m_internalLinks.isEmpty() && m_externalLinks.isEmpty()) {
		m_checkResultEdit->setPlainText(tr("请先输入网页地址并点击“获取链接”"));
		return;
	}

	QStringList matchedLines;
	for (const auto& link : m_internalLinks) {
		// 仅检查分类为 Body 的内链，匹配网址部分（不区分大小写）
		if (link.category == "Body" && link.url.contains(targetPart, Qt::CaseInsensitive)) {
			matchedLines.append(QStringLiteral("锚文本: %1\n内链: %2")
				.arg(link.anchorText, link.url));
		}
	}

	if (matchedLines.isEmpty()) {
		m_checkResultEdit->setPlainText(tr("body块没有这个链接"));
	}
	else {
		m_checkResultEdit->setPlainText(matchedLines.join("\n\n"));
	}
}

void MainWindow::onReplyFinished(QNetworkReply* reply)
{
	reply->deleteLater();
	m_fetchButton->setEnabled(true);

	if (reply->error() != QNetworkReply::NoError) {
		m_statusLabel->setText(tr("获取失败: %1").arg(reply->errorString()));
		QMessageBox::warning(this, tr("错误"), tr("获取网页失败:\n%1").arg(reply->errorString()));
		return;
	}

	QUrl finalUrl = reply->url();
	if (finalUrl.isValid()) {
		m_baseUrl = finalUrl;
	}

	QByteArray data = reply->readAll();
	QString html = decodeBytes(data, reply);

	parseLinks(html, m_baseUrl);

	populateTable(m_internalTable, m_internalLinks);
	populateTable(m_externalTable, m_externalLinks);

	if (auto* group = findChild<QGroupBox*>("internalGroup"))
		group->setTitle(tr("内部链接 (%1)").arg(m_internalLinks.size()));
	if (auto* group = findChild<QGroupBox*>("externalGroup"))
		group->setTitle(tr("外部链接 (%1)").arg(m_externalLinks.size()));

	m_statusLabel->setText(tr("完成: 共找到内部链接 %1 个, 外部链接 %2 个")
		.arg(m_internalLinks.size())
		.arg(m_externalLinks.size()));

	bool hasLinks = !(m_internalLinks.isEmpty() && m_externalLinks.isEmpty());
	m_exportButton->setEnabled(hasLinks);
	m_exportCsvButton->setEnabled(hasLinks);
}

QString MainWindow::decodeBytes(const QByteArray& data, QNetworkReply* reply) const
{
	QString charset;
	QString contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();

	QRegularExpression re("charset=([A-Za-z0-9_\\-]+)", QRegularExpression::CaseInsensitiveOption);
	auto m = re.match(contentType);
	if (m.hasMatch()) charset = m.captured(1);

	if (charset.isEmpty()) {
		QByteArray head = data.left(4096);
		QString headStr = QString::fromLatin1(head);
		QRegularExpression reMeta("charset=[\"']?([A-Za-z0-9_\\-]+)", QRegularExpression::CaseInsensitiveOption);
		auto mMeta = reMeta.match(headStr);
		if (mMeta.hasMatch()) charset = mMeta.captured(1);
	}

	charset = charset.trimmed();

	if (charset.isEmpty() ||
		charset.compare("utf-8", Qt::CaseInsensitive) == 0 ||
		charset.compare("utf8", Qt::CaseInsensitive) == 0) {
		return QString::fromUtf8(data);
	}

	QTextCodec* codec = QTextCodec::codecForName(charset.toLatin1());
	if (codec) return codec->toUnicode(data);

	return QString::fromUtf8(data);
}

void MainWindow::parseLinks(const QString& html, const QUrl& pageUrl)
{
	QUrl effectiveBase = pageUrl;

	// 处理 <base href="...">
	QRegularExpression baseRegex("<base\\s+[^>]*href\\s*=\\s*[\"']([^\"']+)[\"']", QRegularExpression::CaseInsensitiveOption);
	auto baseMatch = baseRegex.match(html);
	if (baseMatch.hasMatch()) {
		QUrl b = pageUrl.resolved(QUrl(baseMatch.captured(1)));
		if (b.isValid()) effectiveBase = b;
	}

	// ==========================================
	// === 页面区域边界划定逻辑 ===

	// 1. 寻找 Header 结束位置
	int headerEnd = html.indexOf("</header>", 0, Qt::CaseInsensitive);
	if (headerEnd == -1) {
		QRegularExpression mainStartRegex("<(?:main|div)[^>]*id\\s*=\\s*[\"'](?:main|content)[\"']", QRegularExpression::CaseInsensitiveOption);
		auto headerMatch = mainStartRegex.match(html);
		if (headerMatch.hasMatch()) headerEnd = headerMatch.capturedStart();
		else headerEnd = html.indexOf("</nav>", 0, Qt::CaseInsensitive);
	}

	// 2. 寻找 Footer 开始位置
	int footerStart = -1;
	QRegularExpression avadaFooter("<(?:div|footer)[^>]*class\\s*=\\s*[\"'][^\"']*fusion-footer", QRegularExpression::CaseInsensitiveOption);
	auto footerMatch = avadaFooter.match(html);
	if (footerMatch.hasMatch()) {
		footerStart = footerMatch.capturedStart();
	}
	else {
		footerStart = html.indexOf("id=\"colophon\"", 0, Qt::CaseInsensitive);
		if (footerStart == -1) footerStart = html.indexOf("id=\"footer\"", 0, Qt::CaseInsensitive);
		if (footerStart == -1) footerStart = html.lastIndexOf("<footer", -1, Qt::CaseInsensitive);
	}

	// 3. 寻找侧边栏 (Sidebar / Hot Tips / Hot Recovery Guides) 开始位置
	int sidebarStart = -1;
	QRegularExpression sidebarRegex("<aside\\b|<(?:aside|div)[^>]*(?:id|class)\\s*=\\s*[\"'][^\"']*(?:sidebar|widget-area|secondary|left-col|left-column)[\"']", QRegularExpression::CaseInsensitiveOption);
	auto sidebarMatch = sidebarRegex.match(html);
	if (sidebarMatch.hasMatch()) {
		sidebarStart = sidebarMatch.capturedStart();
	}
	else {
		sidebarStart = html.indexOf("Hot Recovery Guides", 0, Qt::CaseInsensitive);
		if (sidebarStart == -1) {
			sidebarStart = html.indexOf("Hot Tips", 0, Qt::CaseInsensitive);
		}
	}

	// 确定 Sidebar 的有效结束区间
	int effectiveFooterStart = (footerStart != -1) ? footerStart : html.length();
	int effectiveSidebarEnd = effectiveFooterStart;

	if (sidebarStart != -1) {
		// 优先找 </aside> 闭合标签
		int asideEnd = html.indexOf("</aside>", sidebarStart, Qt::CaseInsensitive);
		if (asideEnd != -1) {
			effectiveSidebarEnd = asideEnd;
		}
		else {
			// 从 sidebarStart 之后开始找正文容器，避免匹配到 header/nav 里的 main-menu
			int mainStart = html.indexOf(QRegularExpression("<(?:main|div)[^>]*(?:id|class)\\s*=\\s*[\"'][^\"']*(?:ifind-main-content|fusion-main|primary|main)[\"']", QRegularExpression::CaseInsensitiveOption), sidebarStart);
			if (mainStart != -1) {
				effectiveSidebarEnd = mainStart;
			}
		}
	}
	// ==========================================

	QRegularExpression aTagRegex("<a\\s+([^>]*)>(.*?)</a>",
		QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
	QRegularExpression hrefRegex("href\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s>]+))", QRegularExpression::CaseInsensitiveOption);

	auto it = aTagRegex.globalMatch(html);
	while (it.hasNext()) {
		auto match = it.next();
		int matchStart = match.capturedStart();
		QString attrs = match.captured(1);
		QString innerHtml = match.captured(2);

		auto hrefMatch = hrefRegex.match(attrs);
		if (!hrefMatch.hasMatch()) continue;

		QString href = hrefMatch.captured(1);
		if (href.isEmpty()) href = hrefMatch.captured(2);
		if (href.isEmpty()) href = hrefMatch.captured(3);
		href = href.trimmed();

		if (href.isEmpty() || href.startsWith('#')) continue;
		if (href.startsWith("javascript:", Qt::CaseInsensitive) ||
			href.startsWith("mailto:", Qt::CaseInsensitive) ||
			href.startsWith("tel:", Qt::CaseInsensitive)) continue;

		QUrl linkUrl(href);
		QUrl resolved = effectiveBase.resolved(linkUrl);

		if (resolved.scheme() != "http" && resolved.scheme() != "https") continue;

		QString anchorText = stripTags(innerHtml);
		anchorText = decodeHtmlEntities(anchorText).simplified();
		if (anchorText.isEmpty()) anchorText = tr("(无锚文本)");

		// CTA 与区域分类判定
		QString category = "Body";

		bool isCTA = attrs.contains("btn", Qt::CaseInsensitive) ||
			attrs.contains("button", Qt::CaseInsensitive) ||
			attrs.contains("fusion-button", Qt::CaseInsensitive) ||
			attrs.contains("cta", Qt::CaseInsensitive);

		QString lowerText = anchorText.toLower();
		if (!isCTA && (lowerText.contains("download") || lowerText.contains("buy") ||
			lowerText.contains("purchase") || lowerText.contains("get pro") ||
			lowerText.contains("store"))) {
			isCTA = true;
		}

		if (isCTA) {
			category = "CTA";
		}
		else if (headerEnd != -1 && matchStart < headerEnd) {
			category = "Header";
		}
		else if (footerStart != -1 && matchStart > footerStart) {
			category = "Footer";
		}
		else if (sidebarStart != -1 && matchStart > sidebarStart && matchStart < effectiveSidebarEnd) {
			category = "Hot Tips";
		}

		LinkInfo info{ category, anchorText, resolved.toString() };

		if (isSameSite(resolved, effectiveBase))
			m_internalLinks.append(info);
		else
			m_externalLinks.append(info);
	}
}
QString MainWindow::stripTags(QString html) const
{
	static QRegularExpression tagRegex("<[^>]*>");
	html.replace(tagRegex, " ");
	return html;
}

QString MainWindow::decodeHtmlEntities(QString text) const
{
	text.replace("&nbsp;", " ");
	text.replace("&lt;", "<");
	text.replace("&gt;", ">");
	text.replace("&quot;", "\"");
	text.replace("&#39;", "'");
	text.replace("&apos;", "'");

	QRegularExpression numEntity("&#(x?)([0-9A-Fa-f]+);", QRegularExpression::CaseInsensitiveOption);
	QString result;
	int lastPos = 0;
	auto it = numEntity.globalMatch(text);
	while (it.hasNext()) {
		auto m = it.next();
		result += text.mid(lastPos, m.capturedStart() - lastPos);
		bool isHex = m.captured(1).compare("x", Qt::CaseInsensitive) == 0;
		bool ok = false;
		uint code = m.captured(2).toUInt(&ok, isHex ? 16 : 10);
		if (ok) result += QChar(code);
		lastPos = m.capturedEnd();
	}
	result += text.mid(lastPos);
	text = result;
	text.replace("&amp;", "&");
	return text;
}

bool MainWindow::isSameSite(const QUrl& a, const QUrl& b) const
{
	QString ha = a.host().toLower();
	QString hb = b.host().toLower();
	if (ha.startsWith("www.")) ha.remove(0, 4);
	if (hb.startsWith("www.")) hb.remove(0, 4);
	return !ha.isEmpty() && ha == hb;
}

void MainWindow::populateTable(QTableWidget* table, const QVector<LinkInfo>& links)
{
	table->setSortingEnabled(false);
	table->setRowCount(links.size());
	for (int i = 0; i < links.size(); ++i) {
		auto* catItem = new QTableWidgetItem(links[i].category);
		auto* textItem = new QTableWidgetItem(links[i].anchorText);
		auto* urlItem = new QTableWidgetItem(links[i].url);

		catItem->setTextAlignment(Qt::AlignCenter);
		textItem->setToolTip(links[i].anchorText);
		urlItem->setToolTip(links[i].url);

		table->setItem(i, 0, catItem);
		table->setItem(i, 1, textItem);
		table->setItem(i, 2, urlItem);
	}
	table->setSortingEnabled(true);
	table->resizeColumnToContents(0);
	table->resizeColumnToContents(1);
}

void MainWindow::onExportClicked()
{
	// 自动获取当前用户的桌面路径并拼接文件名
	QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
	QString fileName = QDir(desktopPath).filePath("links.txt");

	QFile file(fileName);
	// QIODevice::WriteOnly 模式如果遇到同名文件会直接覆盖
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
		QMessageBox::warning(this, tr("错误"), tr("无法写入文件"));
		return;
	}

	QTextStream out(&file);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	out.setEncoding(QStringConverter::Utf8);
#else
	out.setCodec("UTF-8");
#endif
	out.setGenerateByteOrderMark(true);

	out << QStringLiteral("================================================================================\n");
	out << QStringLiteral("网页地址: ") << m_baseUrl.toString() << "\n";
	out << QStringLiteral("================================================================================\n\n");

	writeLinkSection(out, tr("内部链接"), m_internalLinks);
	out << QStringLiteral("--------------------------------------------------------------------------------\n\n");
	writeLinkSection(out, tr("外部链接"), m_externalLinks);

	file.close();
	QMessageBox::information(this, tr("完成"), tr("已自动覆盖并导出到桌面:\n%1").arg(fileName));
}

void MainWindow::writeLinkSection(QTextStream& out, const QString& title, const QVector<LinkInfo>& links) const
{
	out << QStringLiteral("===== %1 (%2) =====\n\n").arg(title).arg(links.size());

	if (links.isEmpty()) {
		out << QStringLiteral("  (无链接)\n\n");
		return;
	}

	// 新增了 "Hot Tips"，按区块顺序打印
	QStringList order = { "Header", "CTA", "Body", "Hot Tips", "Footer" };
	for (const QString& cat : order) {
		QVector<LinkInfo> catLinks;
		for (const auto& link : links) {
			if (link.category == cat) catLinks.append(link);
		}

		if (catLinks.isEmpty()) continue;

		out << QStringLiteral("  [%1] (%2)\n").arg(cat).arg(catLinks.size());
		for (int i = 0; i < catLinks.size(); ++i) {
			out << QStringLiteral("    %1. %2\n").arg(i + 1, 3).arg(catLinks[i].anchorText);
			out << QStringLiteral("        -> %1\n\n").arg(catLinks[i].url);
		}
	}
}
void MainWindow::onExportCsvClicked()
{
	// 自动获取当前用户的桌面路径并拼接文件名
	QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
	QString fileName = QDir(desktopPath).filePath("links.csv");

	QFile file(fileName);
	// QIODevice::WriteOnly 模式如果遇到同名文件会直接覆盖
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
		QMessageBox::warning(this, tr("错误"), tr("无法写入文件"));
		return;
	}

	QTextStream out(&file);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
	out.setEncoding(QStringConverter::Utf8);
#else
	out.setCodec("UTF-8");
#endif
	out.setGenerateByteOrderMark(true);

	// 显式使用 QStringLiteral 避免 Local8Bit 误转码
	out << QStringLiteral("链接类型,位置分类,序号,锚文本,链接地址\n");

	int index = 1;
	for (const auto& link : m_internalLinks) {
		QString text = link.anchorText;
		text.replace("\"", "\"\"");
		out << QStringLiteral("\"内部链接\",\"%1\",%2,\"%3\",\"%4\"\n")
			.arg(link.category).arg(index++).arg(text).arg(link.url);
	}

	index = 1;
	for (const auto& link : m_externalLinks) {
		QString text = link.anchorText;
		text.replace("\"", "\"\"");
		out << QStringLiteral("\"外部链接\",\"%1\",%2,\"%3\",\"%4\"\n")
			.arg(link.category).arg(index++).arg(text).arg(link.url);
	}

	file.close();
	QMessageBox::information(this, tr("完成"), tr("已自动覆盖并导出 CSV 到桌面:\n%1").arg(fileName));
}