/**************************************************************************
* Otter Browser: Web browser controlled by the user, not vice-versa.
* Copyright (C) 2017 - 2027 Michal Dutkiewicz aka Emdek <michal@emdek.pl>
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

#ifndef OTTER_ITEMMODEL_H
#define OTTER_ITEMMODEL_H

#include <QtGui/QStandardItemModel>

namespace Otter
{

class ItemModel : public QStandardItemModel
{
	Q_OBJECT

public:
	enum ItemType
	{
		UnknownType = 0,
		RootType,
		TrashType,
		FolderType,
		EntryType,
		SeparatorType
	};

	enum ItemRole
	{
		TitleRole = Qt::DisplayRole,
		UrlRole = Qt::StatusTipRole,
		DescriptionRole = Qt::ToolTipRole,
		TypeRole = Qt::UserRole,
		IdentifierRole,
		TranslationContextRole,
		IsTrashedRole,
		UserRole
	};

	class Item : public QStandardItem
	{
	public:
		explicit Item(ItemModel::ItemType type = EntryType);
		explicit Item(const QString &title, ItemModel::ItemType type = EntryType);
		explicit Item(const QIcon &icon, const QString &title, ItemModel::ItemType type = EntryType);

		Item* getParent() const;
		Item* getChild(int index) const;
		QVariant data(int role) const override;
		ItemModel::ItemType getType() const;
		bool isFolder() const;
		bool isAncestorOf(Item *child) const;

	protected:
		void setup(ItemModel::ItemType type);
	};

	class ItemMapper : public QObject
	{
	public:
		explicit ItemMapper(ItemModel *parent);

		Item* getItem(const QModelIndex &index) const;
		Item* getItem(quint64 identifier) const;
		QVector<Item*> getItems(const QUrl &url) const;

	protected:
		void itemAdded(Item *item);
		void itemTrashed(Item *item);
		void itemRestored(Item *item);
		void itemRemoved(Item *item);
		void addItemUrl(Item *item);
		void removeItemUrl(Item *item);

		friend class ItemModel;
		friend class TrashableItemModel;

	private:
		ItemModel *m_model;
		QHash<QUrl, QVector<Item*> > m_urls;
		QMap<quint64, Item*> m_identifiers;
	};

	explicit ItemModel(QObject *parent = nullptr);

	virtual void insertRow(Item *item = nullptr, QStandardItem *parent = nullptr, int row = -1, ItemType type = EntryType);
	virtual void insertRow(const QList<Item*> &items, QStandardItem *parent = nullptr, int row = -1, ItemType type = EntryType);
	void insertSeparator(QStandardItem *parent = nullptr, int row = -1, int count = 1);
	virtual void removeItem(Item *item);
	void setExclusive(bool isExclusive);
	QMimeData* mimeData(const QModelIndexList &indexes) const override;
	QVariant data(const QModelIndex &index, int role) const override;
	QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
	static QVariant getItemData(QStandardItem *item, int role);
	static QVariant createDecoration(const QVariant &icon = {});
	QVariantList getAllData(int role, int column = -1, const QModelIndex &parent = {}) const;
	bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent) override;
	bool isExclusive() const;
	bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;

protected:
	void setupItem(QStandardItem *item, ItemType type);
	void resetCheckState(const QModelIndex &parent);
	void setMapper(ItemMapper *mapper);
	ItemMapper* getMapper() const;
	bool hasMapper() const;

private:
	ItemMapper *m_mapper;
	bool m_isExclusive;
	bool m_isIgnoringCheckStateReset;

signals:
	void modelModified();
};

class TrashableItemModel : public ItemModel
{
	Q_OBJECT

public:
	explicit TrashableItemModel(QObject *parent = nullptr);

	void trashItem(Item *item);
	void restoreItem(Item *item);
	Item* getRootItem() const;
	Item* getTrashItem() const;

public slots:
	void emptyTrash();

protected:
	struct ItemLocation final
	{
		quint64 parent = 0;
		int row = -1;
	};

private:
	Item *m_rootItem;
	Item *m_trashItem;
	QHash<Item*, ItemLocation> m_originalLocations;
};

}

#endif
