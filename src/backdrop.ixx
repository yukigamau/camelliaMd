module;
#include <QtWidgets/QtWidgets>

export module cam.ui:backdrop;

export {
	struct Backdrop
	{
		QString file, accent;
		QRectF crop;
		int brightness = 0;
		bool enabled = true;
		bool glass[4] = {true, true, false, false};
		QImage image, plain, frost;
#ifdef CAM_HARMONY_UI
		QSize canvasSize;
#endif
		bool light = false;
		void load(QSettings &settings, bool white)
		{
			auto previousFile = file;
            auto previousCrop=crop;
            crop=settings.value("view/crop").toRectF().intersected(QRectF(0,0,1,1));
			bool previousEnabled = enabled, previousLight = light;
			int previousBrightness = brightness;
			light = white;
			enabled = settings.value("view/imageEnabled", true).toBool();
			file = settings.value("view/image").toString();
			accent = settings.value("view/accent").toString();
			brightness = qBound(-100, settings.value("view/brightness").toInt(), 100);
			for (int i = 0; i < 4; ++i)
				glass[i] = settings.value("view/blur" + QString::number(i), i < 2).toBool();
			if (previousCrop != crop || previousFile != file || previousEnabled != enabled || (enabled && !file.isEmpty() && image.isNull()))
				readImage();
			else if (previousLight != light || previousBrightness != brightness)
			{
				invalidateCache();
			}
		}
		void invalidateCache()
		{
			plain = {};
			frost = {};
		}
		void readImage()
		{
			invalidateCache();
			image = {};
			if (!enabled || file.isEmpty())
				return;
			QImageReader reader(file);
			reader.setAutoTransform(true);
			if (reader.size().expandedTo(QSize(4096, 4096)) != QSize(4096, 4096))
				reader.setScaledSize(reader.size().scaled(4096, 4096, Qt::KeepAspectRatio));
			image = reader.read();
		}
		// Three separable box passes approximate a Gaussian. Clamp edges to avoid dark borders.
		static void blur(const QImage &src, QImage &dst, int radius)
		{
			const int w = src.width(), count = radius * 2 + 1;
			for (int y = 0; y < src.height(); ++y)
			{
				auto row = reinterpret_cast<const QRgb *>(src.constScanLine(y));
				int r = 0, g = 0, b = 0;
				auto add = [&](int x, int sign)
				{
					QRgb pixel = row[qBound(0, x, w - 1)];
					r += sign * qRed(pixel);
					g += sign * qGreen(pixel);
					b += sign * qBlue(pixel);
				};
				for (int i = -radius; i <= radius; ++i)
					add(i, 1);
				for (int x = 0; x < w; ++x)
				{
					reinterpret_cast<QRgb *>(dst.scanLine(x))[y] =
						qRgb((r + radius) / count, (g + radius) / count, (b + radius) / count);
					add(x - radius, -1);
					add(x + radius + 1, 1);
				}
			}
		}
		void paint(QPainter &painter, QWidget *target, int region)
		{
			if (image.isNull())
				return;
			auto size = target->window()->size();
			if (size.isEmpty())
				return;
#ifdef CAM_HARMONY_UI
			if (canvasSize.width() == size.width())
				size = size.expandedTo(canvasSize);
			// Cache at the backing store resolution, including fractional display scales.
			const auto scale = target->devicePixelRatioF();
			prepare(size * scale, region);
			plain.setDevicePixelRatio(scale);
			if (!frost.isNull()) frost.setDevicePixelRatio(scale);
#else
			prepare(size, region);
#endif
			painter.drawImage(-target->mapTo(target->window(), QPoint()), glass[region] ? frost : plain);
		}
		void prepare(QSize size, int region)
		{
			if (plain.size() != size)
			{
				plain = QImage(size, QImage::Format_RGB32);
				plain.fill(light ? Qt::white : Qt::black);
				QPainter p(&plain);
				p.setRenderHint(QPainter::SmoothPixmapTransform);
				auto src = QRect(QPoint(), size.scaled(image.size(), Qt::KeepAspectRatio));
				if(crop.isValid()){
                    auto area=QRectF(crop.x()*image.width(),crop.y()*image.height(),crop.width()*image.width(),crop.height()*image.height()).toAlignedRect().intersected(image.rect());
                    src.setSize(size.scaled(area.size(),Qt::KeepAspectRatio));
                    src.moveCenter(area.center());
                } else src.moveCenter(image.rect().center());
				p.drawImage(plain.rect(), image, src);
				int value = brightness < 0 ? 0 : 255;
				p.fillRect(plain.rect(), QColor(value, value, value, qRound(qAbs(brightness) * 2.55)));
				p.end();
				frost = {};
			}
			if ((region == 4 || glass[region]) && frost.isNull())
			{
				auto small = plain
								 .scaled(qMax(1, size.width() / 4), qMax(1, size.height() / 4), Qt::IgnoreAspectRatio,
										 Qt::SmoothTransformation)
								 .convertToFormat(QImage::Format_RGB32);
				QImage tmp(small.size().transposed(), QImage::Format_RGB32);
				for (int radius : {8, 9, 10})
				{
					blur(small, tmp, radius);
					blur(tmp, small, radius);
				}
				frost = small.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
				quint32 seed = 42;
				for (int y = 0; y < size.height(); ++y)
				{
					auto row = reinterpret_cast<QRgb *>(frost.scanLine(y));
					for (int x = 0; x < size.width(); ++x)
					{
						auto pixel = row[x];
						int grey = qGray(pixel);
						seed = 1664525u * seed + 1013904223u;
						int grain = int(seed >> 30) - 1;
						auto tone = [&](int c)
						{
							int saturated = c + (c - grey) / 3;
							return qBound(0, (saturated * 57 + (light ? 249 : 18) * 43) / 100 + grain, 255);
						};
						row[x] = qRgb(tone(qRed(pixel)), tone(qGreen(pixel)), tone(qBlue(pixel)));
					}
				}
			}
		}
	};
}
