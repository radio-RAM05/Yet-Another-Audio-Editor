#include "FileListWidget.h"

#include <QDrag>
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

void FileListWidget::startDrag(Qt::DropActions supportedActions)
{
    const QList<QListWidgetItem*> items = selectedItems();
    if (items.isEmpty()) {
        return;
    }
    const qulonglong id = items.first()->data(Qt::UserRole).toULongLong();
    if (id == 0) {
        return;
    }
    auto* drag = new QDrag(this);
    auto* mime = new QMimeData;
    mime->setData(QString::fromLatin1(fileIdMimeType), QByteArray::number(id));
    drag->setMimeData(mime);
    drag->exec(supportedActions, Qt::CopyAction);
}
