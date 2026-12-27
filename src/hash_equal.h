#pragma once
#include <QHash>

// Clang 18 can leave Qt's hidden friend operator== unresolved in named modules.
// Compare by key so insertion order and missing default-valued entries are handled.
namespace cam
{
	template <typename T> bool equalEntries(const QHash<int, T> &left, const QHash<int, T> &right)
	{
		if (left.size() != right.size())
			return false;
		for (auto it = left.cbegin(); it != left.cend(); ++it)
		{
			auto other = right.constFind(it.key());
			if (other == right.cend() || !(it.value() == other.value()))
				return false;
		}
		return true;
	}
}
