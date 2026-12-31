/**************************************************************************
* Otter Browser: Web browser controlled by the user, not vice-versa.
* Copyright (C) 2017 - 2026 Michal Dutkiewicz aka Emdek <michal@emdek.pl>
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program. If not, see <http://www.gnu.org/licenses/>.
*
**************************************************************************/

#include "ItemModel.h"
#include "Utils.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QMimeData>

namespace Otter
{

ItemModel::Item::Item(ItemModel::ItemType type) : QStandardItem()
{
	setup(type);
}

ItemModel::Item::Item(const QString &title, ItemModel::ItemType type) : QStandardItem(title)
{
	setup(type);
}

ItemModel::Item::Item(const QIcon &icon, const QString &title, ItemModel::ItemType type) : QStandardItem(icon, title)
{
	setup(type);
}

void ItemModel::Item::setup(ItemModel::ItemType type)
{
	setData(type, TypeRole);

	switch (type)
	{
		case RootType:
			setDragEnabled(false);

			break;
		case TrashType:
			setDragEnabled(false);
			setEnabled(false);

			break;
		case EntryType:
			setFlags(flags() | Qt::ItemNeverHasChildren);

			break;
		case SeparatorType:
			setData(QLatin1String("separator"), Qt::AccessibleDescriptionRole);
			setFlags(Qt::ItemIsEnabled | Qt::ItemNeverHasChildren);

			break;
		default:
			break;
	}
}

ItemModel::Item *ItemModel::Item::getParent() const
{
	return static_cast<Item*>(parent());
}

ItemModel::Item* ItemModel::Item::getChild(int index) const
{
	return static_cast<Item*>(child(index, 0));
}

QVariant ItemModel::Item::data(int role) const
{
	if (role == TitleRole || role == DescriptionRole)
	{
		const QString context(data(TranslationContextRole).toString());

		if (!context.isEmpty())
		{
			return QCoreApplication::translate(context.toUtf8().constData(), QStandardItem::data(role).toString().toUtf8().constData());
		}
	}

	return QStandardItem::data(role);
}

ItemModel::ItemType ItemModel::Item::getType() const
{
	return static_cast<ItemModel::ItemType>(QStandardItem::data(TypeRole).toInt());
}

bool ItemModel::Item::isFolder() const
{
	switch (static_cast<ItemModel::ItemType>(data(TypeRole).toInt()))
	{
		case RootType:
		case TrashType:
		case FolderType:
			return true;
		default:
			return false;
	}

	return false;
}

bool ItemModel::Item::isAncestorOf(Item *child) const
{
	if (child == nullptr || child == this)
	{
		return false;
	}

	QStandardItem *parent(child->parent());

	while (parent)
	{
		if (parent == this)
		{
			return true;
		}

		parent = parent->parent();
	}

	return false;
}

ItemModel::ItemMapper::ItemMapper(ItemModel *parent) : QObject(parent),
	m_model(parent)
{
}

void ItemModel::ItemMapper::itemAdded(Item *item)
{
	const quint64 identifier(m_identifiers.isEmpty() ? 1 : (m_identifiers.lastKey() + 1));

	m_identifiers[identifier] = item;

	item->setData(identifier, IdentifierRole);

	addItemUrl(item);
}

void ItemModel::ItemMapper::itemTrashed(Item *item)
{
	removeItemUrl(item);
}

void ItemModel::ItemMapper::itemRestored(Item *item)
{
	addItemUrl(item);
}

void ItemModel::ItemMapper::itemRemoved(Item *item)
{
	const quint64 identifier(item->data(IdentifierRole).toULongLong());

	if (identifier > 0 && m_identifiers.contains(identifier))
	{
		m_identifiers.remove(identifier);
	}

	removeItemUrl(item);
}

void ItemModel::ItemMapper::addItemUrl(Item *item)
{
	if (!item)
	{
		return;
	}

	switch (item->data(TypeRole).toInt())
	{
		case EntryType:
			{
				const QUrl url(Utils::normalizeUrl(item->data(UrlRole).toUrl()));

				if (!url.isEmpty())
				{
					if (!m_urls.contains(url))
					{
						m_urls[url] = {};
					}

					m_urls[url].append(item);
				}
			}

			break;
		case FolderType:
			for (int i = 0; i < item->rowCount(); ++i)
			{
				addItemUrl(item->getChild(i));
			}

			break;
		default:
			break;
	}
}

void ItemModel::ItemMapper::removeItemUrl(Item *item)
{
	if (!item)
	{
		return;
	}

	switch (item->data(TypeRole).toInt())
	{
		case EntryType:
			{
				const QUrl url(Utils::normalizeUrl(item->data(UrlRole).toUrl()));

				if (!url.isEmpty() && m_urls.contains(url))
				{
					m_urls[url].removeAll(item);

					if (m_urls[url].isEmpty())
					{
						m_urls.remove(url);
					}
				}
			}

			break;
		case FolderType:
			for (int i = 0; i < item->rowCount(); ++i)
			{
				removeItemUrl(item->getChild(i));
			}

			break;
		default:
			break;
	}
}

ItemModel::Item* ItemModel::ItemMapper::getItem(const QModelIndex &index) const
{
	Item *item(static_cast<Item*>(m_model->itemFromIndex(index)));

	if (item)
	{
		return item;
	}

	const QVariant data(index.data(IdentifierRole));

	return (data.isValid() ? getItem(data.toULongLong()) : nullptr);
}

ItemModel::Item* ItemModel::ItemMapper::getItem(quint64 identifier) const
{
	if (m_identifiers.contains(identifier))
	{
		return m_identifiers[identifier];
	}

	return nullptr;
}

QVector<ItemModel::Item*> ItemModel::ItemMapper::getItems(const QUrl &url) const
{
	const QUrl normalizedUrl(Utils::normalizeUrl(url));
	QVector<ItemModel::Item*> items;

	if (m_urls.contains(url))
	{
		items = m_urls[url];
	}

	if (url != normalizedUrl && m_urls.contains(normalizedUrl))
	{
		items.append(m_urls[normalizedUrl]);
	}

	return items;
}

ItemModel::ItemModel(QObject *parent) : QStandardItemModel(parent),
	m_mapper(nullptr),
	m_isExclusive(false),
	m_isIgnoringCheckStateReset(true)
{
	connect(this, &ItemModel::itemChanged, this, &ItemModel::modelModified);
	connect(this, &ItemModel::rowsInserted, this, &ItemModel::modelModified);
	connect(this, &ItemModel::rowsRemoved, this, &ItemModel::modelModified);
	connect(this, &ItemModel::rowsMoved, this, &ItemModel::modelModified);
}

void ItemModel::setupItem(QStandardItem *item, ItemType type)
{
	item->setData(type, TypeRole);

	if (type != FolderType)
	{
		item->setFlags((item->flags() & ~Qt::ItemIsDropEnabled) | Qt::ItemNeverHasChildren);
	}
}

void ItemModel::resetCheckState(const QModelIndex &parent)
{
	for (int i = 0; i < rowCount(parent); ++i)
	{
		const QModelIndex index(this->index(i, 0, parent));

		if (static_cast<Qt::CheckState>(index.data(Qt::CheckStateRole).toInt()) != Qt::Unchecked)
		{
			setData(index, Qt::Unchecked, Qt::CheckStateRole);
		}

		if (static_cast<ItemType>(index.data(TypeRole).toInt()) == FolderType)
		{
			resetCheckState(index);
		}
	}
}

void ItemModel::insertRow(Item *item, QStandardItem *parent, int row, ItemType type)
{
	if (!item)
	{
		item = new Item();
	}

	if (!parent)
	{
		parent = invisibleRootItem();
	}

	setupItem(item, type);

	if (row >= 0)
	{
		parent->insertRow(row, item);
	}
	else
	{
		parent->appendRow(item);
	}

	if (m_mapper && type == EntryType)
	{
		m_mapper->itemAdded(item);
	}

	emit modelModified();
}

void ItemModel::insertRow(const QList<Item*> &items, QStandardItem *parent, int row, ItemType type)
{
	if (!parent)
	{
		parent = invisibleRootItem();
	}

	QList<QStandardItem*> list;
	list.reserve(items.count());

	for (Item *item: items)
	{
		setupItem(item, type);

		list.append(item);
	}

	if (row >= 0)
	{
		parent->insertRow(row, list);
	}
	else
	{
		parent->appendRow(list);
	}

	if (m_mapper && type == EntryType && items.count() > 0)
	{
		m_mapper->itemAdded(items[0]);
	}

	emit modelModified();
}

void ItemModel::insertSeparator(QStandardItem *parent, int row, int count)
{
	QList<Item*> items;
	items.reserve(count);

	for (int i = 0; i < count; ++i)
	{
		items.append(new Item());
	}

	insertRow(items, parent, row, SeparatorType);
}

void ItemModel::removeItem(Item *item)
{
	if (!item)
	{
		return;
	}

	if (m_mapper)
	{
		m_mapper->itemRemoved(item);
	}

	item->parent()->removeRow(item->row());

	emit modelModified();
}

void ItemModel::setMapper(ItemMapper *mapper)
{
	m_mapper = mapper;
}

void ItemModel::setExclusive(bool isExclusive)
{
	m_isExclusive = isExclusive;
}

ItemModel::ItemMapper* ItemModel::getMapper() const
{
	return m_mapper;
}

QMimeData* ItemModel::mimeData(const QModelIndexList &indexes) const
{
	QMimeData *mimeData(QStandardItemModel::mimeData(indexes));

	if (indexes.count() == 1)
	{
		mimeData->setProperty("x-item-index", indexes.value(0));
	}

	return mimeData;
}

QVariant ItemModel::data(const QModelIndex &index, int role) const
{
	if (role == Qt::AccessibleDescriptionRole && static_cast<ItemType>(QStandardItemModel::data(index, TypeRole).toInt()) == SeparatorType)
	{
		return QLatin1String("separator");
	}

	return QStandardItemModel::data(index, role);
}

QVariant ItemModel::headerData(int section, Qt::Orientation orientation, int role) const
{
	if (role == Qt::DecorationRole && !QStandardItemModel::headerData(section, orientation, Qt::CheckStateRole).isNull())
	{
		QPixmap pixmap(16, 16);
		pixmap.fill(Qt::transparent);

		return pixmap;
	}

	return QStandardItemModel::headerData(section, orientation, role);
}

QVariant ItemModel::getItemData(QStandardItem *item, int role)
{
	return (item ? item->data(role) : QVariant());
}

QVariant ItemModel::createDecoration(const QVariant &icon)
{
	if (icon.isNull())
	{
		return QColor(Qt::transparent);
	}

	return icon;
}

QVariantList ItemModel::getAllData(int role, int column, const QModelIndex &parent) const
{
	const int rowAmount(rowCount(parent));
	const bool useAllColumns(column < 0);
	QVariantList data;
	data.reserve(rowAmount);

	for (int i = 0; i < rowAmount; ++i)
	{
		const QModelIndex rowIndex(index(i, 0, parent));

		if (useAllColumns)
		{
			const int columnAmount(columnCount(rowIndex));

			for (int j = 0; j < columnAmount; ++j)
			{
				const QVariant value(index(i, j, parent).data(role));

				if (!value.isNull())
				{
					data.append(value);
				}
			}
		}
		else
		{
			const QVariant value(index(i, column, parent).data(role));

			if (!value.isNull())
			{
				data.append(value);
			}
		}

		if (static_cast<ItemType>(rowIndex.data(TypeRole).toInt()) == FolderType)
		{
			data.append(getAllData(role, column, rowIndex));
		}
	}

	return data;
}

bool ItemModel::hasMapper() const
{
	return (m_mapper != nullptr);
}

bool ItemModel::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent)
{
	if (static_cast<ItemType>(parent.data(TypeRole).toInt()) != FolderType)
	{
		return QStandardItemModel::dropMimeData(data, action, row, 0, parent);
	}

	QStandardItem *item(itemFromIndex(data->property("x-item-index").toModelIndex()));
	QStandardItem *targetItem(itemFromIndex(parent.sibling(parent.row(), 0)));

	if (!targetItem)
	{
		targetItem = invisibleRootItem();
	}

	if (!item || !targetItem)
	{
		return QStandardItemModel::dropMimeData(data, action, row, column, parent);
	}

	const QList<QStandardItem*> sourceItems(item->parent() ? item->parent()->takeRow(item->row()) : takeRow(item->row()));

	if (sourceItems.isEmpty())
	{
		return false;
	}

	if (row < 0)
	{
		targetItem->appendRow(sourceItems);
	}
	else
	{
		if (item->parent() == targetItem && item->row() < row)
		{
			--row;
		}

		targetItem->insertRow(row, sourceItems);
	}

	return true;
}

bool ItemModel::isExclusive() const
{
	return m_isExclusive;
}

bool ItemModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
	if (role == Qt::CheckStateRole && m_isExclusive)
	{
		if (m_isIgnoringCheckStateReset && !value.toBool())
		{
			return false;
		}

		if (value.toBool())
		{
			m_isIgnoringCheckStateReset = false;

			resetCheckState({});

			m_isIgnoringCheckStateReset = true;
		}
	}

	emit modelModified();

	return QStandardItemModel::setData(index, value, role);
}

TrashableItemModel::TrashableItemModel(QObject *parent) : ItemModel(parent),
	m_rootItem(new Item(RootType)),
	m_trashItem(new Item(TrashType))
{
	insertRow(m_rootItem);
	insertRow(m_trashItem);
}

void TrashableItemModel::trashItem(Item *item)
{
	if (!item || !m_trashItem)
	{
		return;
	}

	const ItemType type(item->getType());

	if (type == RootType || type == TrashType)
	{
		return;
	}

	if (type == SeparatorType || item->data(IsTrashedRole).toBool())
	{
		item->parent()->removeRow(item->row());

		return;
	}

	ItemLocation location;
	location.parent = item->data(IdentifierRole).toULongLong();
	location.row = item->row();

	m_originalLocations[item] = location;

	m_trashItem->appendRow(item->parent()->takeRow(item->row()));
	m_trashItem->setEnabled(true);

	if (hasMapper())
	{
		getMapper()->itemRemoved(item);
	}

	emit modelModified();
}

void TrashableItemModel::restoreItem(Item *item)
{
	if (!item || !m_rootItem || !m_trashItem || !hasMapper())
	{
		return;
	}

	Item *parentItem(m_originalLocations.contains(item) ? getMapper()->getItem(m_originalLocations[item].parent) : m_rootItem);

	if (!parentItem || parentItem->getType() != FolderType)
	{
		parentItem = m_rootItem;
	}

	if (m_originalLocations.contains(item))
	{
		parentItem->insertRow(m_originalLocations[item].row, item->parent()->takeRow(item->row()));

		m_originalLocations.remove(item);
	}
	else
	{
		parentItem->appendRow(item->parent()->takeRow(item->row()));
	}

	getMapper()->itemRestored(item);

	m_trashItem->setEnabled(m_trashItem->hasChildren());

	emit modelModified();
}

void TrashableItemModel::emptyTrash()
{
	if (m_trashItem->hasChildren())
	{
		m_trashItem->removeRows(0, m_trashItem->rowCount());
		m_trashItem->setEnabled(false);

		m_originalLocations.clear();

		emit modelModified();
	}
}

ItemModel::Item* TrashableItemModel::getRootItem() const
{
	return m_rootItem;
}

ItemModel::Item* TrashableItemModel::getTrashItem() const
{
	return m_trashItem;
}

}
