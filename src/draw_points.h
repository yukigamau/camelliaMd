#pragma once
#include <QPainter>
#include <initializer_list>

namespace drawing
{
	// Avoid emitting QPolygonF's inherited initializer-list constructor in multiple Clang module partitions.
	inline void polyline(QPainter &p, std::initializer_list<QPointF> points)
	{
		p.drawPolyline(points.begin(), static_cast<int>(points.size()));
	}

	inline void polygon(QPainter &p, std::initializer_list<QPointF> points)
	{
		p.drawPolygon(points.begin(), static_cast<int>(points.size()));
	}
}
