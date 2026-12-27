#pragma once
// MicroTeX's resource-reader subset, backed by Qt Core's streaming XML parser.
#include <QXmlStreamReader>
#include <QFile>
#include <deque>
#include <list>
namespace tinyxml2
{
	constexpr int XML_SUCCESS = 0, COLLAPSE_WHITESPACE = 1;
	struct XMLAttribute
	{
		QByteArray name, value;
		XMLAttribute *next = nullptr;
		const char *Name() const
		{
			return name.constData();
		}
		const XMLAttribute *Next() const
		{
			return next;
		}
	};
	struct XMLElement
	{
		QByteArray name;
		XMLElement *next = nullptr;
		std::list<XMLElement> children;
		std::deque<XMLAttribute> attrs;
		const char *Name() const
		{
			return name.constData();
		}
		const XMLAttribute *FirstAttribute() const
		{
			return attrs.empty() ? nullptr : &attrs.front();
		}
		const XMLAttribute *FindAttribute(const char *key) const
		{
			for (auto &a : attrs)
				if (a.name == key)
					return &a;
			return nullptr;
		}
		const char *Attribute(const char *key) const
		{
			auto a = FindAttribute(key);
			return a ? a->value.constData() : nullptr;
		}
		const XMLElement *FirstChildElement(const char *key = nullptr) const
		{
			for (auto &e : children)
				if (!key || e.name == key)
					return &e;
			return nullptr;
		}
		const XMLElement *NextSiblingElement(const char *key = nullptr) const
		{
			for (auto e = next; e; e = e->next)
				if (!key || e->name == key)
					return e;
			return nullptr;
		}
		int QueryIntAttribute(const char *k, int *v) const
		{
			bool ok;
			*v = QByteArray(Attribute(k)).toInt(&ok);
			return !ok;
		}
		int QueryAttribute(const char *k, int *v) const
		{
			return QueryIntAttribute(k, v);
		}
		int QueryFloatAttribute(const char *k, float *v) const
		{
			bool ok;
			*v = QByteArray(Attribute(k)).toFloat(&ok);
			return !ok;
		}
		int QueryBoolAttribute(const char *k, bool *v) const
		{
			QByteArray b(Attribute(k));
			if (b == "true" || b == "1")
				*v = true;
			else if (b == "false" || b == "0")
				*v = false;
			else
				return 1;
			return 0;
		}
		void read(QXmlStreamReader &r)
		{
			name = r.name().toUtf8();
			for (auto a : r.attributes())
			{
				auto prev = attrs.empty() ? nullptr : &attrs.back();
				attrs.push_back({a.name().toUtf8(), a.value().toUtf8()});
				if (prev)
					prev->next = &attrs.back();
			}
			while (r.readNextStartElement())
			{
				auto prev = children.empty() ? nullptr : &children.back();
				children.emplace_back();
				if (prev)
					prev->next = &children.back();
				children.back().read(r);
			}
		}
	};
	struct XMLDocument
	{
		XMLElement root;
		XMLDocument(bool = true, int = 0)
		{
		}
		XMLElement *RootElement()
		{
			return &root;
		}
		int LoadFile(const char *path)
		{
			QFile f(QString::fromUtf8(path));
			if (!f.open(QIODevice::ReadOnly))
				return 1;
			QXmlStreamReader r(&f);
			if (!r.readNextStartElement())
				return 1;
			root.read(r);
			return r.hasError();
		}
	};
} // namespace tinyxml2
