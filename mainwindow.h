#pragma once

#include <QMainWindow>
#include <QUrl>
#include <QVector>
#include <QString>

class QLineEdit;
class QPushButton;
class QLabel;
class QTableWidget;
class QTextEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QTextStream;

class MainWindow : public QMainWindow
{
	Q_OBJECT

public:
	explicit MainWindow(QWidget* parent = nullptr);

private slots:
	void onFetchClicked();
	void onCheckClicked();       // 新增：检查Body内链
	void onReplyFinished(QNetworkReply* reply);
	void onExportClicked();      // 导出到 TXT
	void onExportCsvClicked();   // 导出到 CSV

private:
	// 一条链接信息：分类 + 锚文本 + 解析后的完整URL
	struct LinkInfo {
		QString category;
		QString anchorText;
		QString url;
	};

	void parseLinks(const QString& html, const QUrl& pageUrl);
	void populateTable(QTableWidget* table, const QVector<LinkInfo>& links);
	void writeLinkSection(QTextStream& out, const QString& title, const QVector<LinkInfo>& links) const;
	bool isSameSite(const QUrl& a, const QUrl& b) const;
	QString decodeHtmlEntities(QString text) const;
	QString stripTags(QString html) const;
	QString decodeBytes(const QByteArray& data, QNetworkReply* reply) const;

	QLineEdit* m_urlEdit = nullptr;
	QPushButton* m_fetchButton = nullptr;

	// 新增：检查功能控件
	QLineEdit* m_checkEdit = nullptr;
	QPushButton* m_checkButton = nullptr;
	QTextEdit* m_checkResultEdit = nullptr;

	QPushButton* m_exportButton = nullptr;
	QPushButton* m_exportCsvButton = nullptr;
	QLabel* m_statusLabel = nullptr;
	QTableWidget* m_internalTable = nullptr;
	QTableWidget* m_externalTable = nullptr;
	QNetworkAccessManager* m_manager = nullptr;

	QUrl m_baseUrl;
	QVector<LinkInfo> m_internalLinks;
	QVector<LinkInfo> m_externalLinks;
};