#include "FileListWidget.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>

namespace {
const char* fileIdMimeType = "application/x-yaee-file-id";
}

FileListWidget::FileListWidget(QWidget* parent)
    : QListWidget(parent)
{
    setSelectionMode(QAbstractItemView::SingleSelection);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDefaultDropAction(Qt::CopyAction);
    setDragDropMode(QAbstractItemView::DragDrop);
}

void FileListWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
        return;
    }
    QListWidget::dragEnterEvent(event);
}

void FileListWidget::dropEvent(QDropEvent* event)
{
    if (event->mimeData()->hasUrls()) {
        QStringList paths;
        for (const QUrl& url : event->mimeData()->urls()) {
            if (url.isLocalFile()) {
                paths.push_back(url.toLocalFile());
            }
        }
        if (!paths.isEmpty()) {
            emit filesDropped(paths);
            event->acceptProposedAction();
            return;
        }
    }
    QListWidget::dropEvent(event);
}

QStringList FileListWidget::mimeTypes() const
{
    QStringList types = QListWidget::mimeTypes();
    types.push_back(QString::fromLatin1(fileIdMimeType));
    return types;
}

QMimeData* FileListWidget::mimeData(const QList<QListWidgetItem*> items) const
{
    QMimeData* data = QListWidget::mimeData(items);
    if (data != nullptr) {
        QByteArray ids;
        for (const QListWidgetItem* item : items) {
            if (item == nullptr) {
                continue;
            }
            const qulonglong id = item->data(Qt::UserRole).toULongLong();
            if (id != 0) {
                if (!ids.isEmpty()) {
                    ids.append(';');
                }
                ids.append(QByteArray::number(id));
            }
        }
        data->setData(QString::fromLatin1(fileIdMimeType), ids);
    }
    return data;
}
