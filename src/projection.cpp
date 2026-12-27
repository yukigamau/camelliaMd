module;
#include "locale_ui.h"
#include <QtWidgets/QtWidgets>
#ifdef _WIN32
#include <windows.h>
#endif
module cam.ui;

void Editor::bindEdge(QScrollBar *bar)
{
	edgeBar = bar;

	connect(bar, &QScrollBar::valueChanged, this, &Editor::scrollPixels);
	connect(verticalScrollBar(), &QScrollBar::valueChanged, this,
			[this]
			{
				if (!scrolling)
				{
					scrollInset = 0;
					paper->insetRow = -1;
					if (viewportMargins().top())
						setViewportMargins(0, 0, 0, 0);
				}
			});
}
void Editor::updateScroll()
{
	if (!edgeBar || scrolling)
		return;
	QScopedValueRollback<bool> guard(scrolling, true);
	QSignalBlocker block(edgeBar);
	rowY.clear();
	rowY.reserve(document()->blockCount() + 1);
	int y = 0;
	paper->insetRow = -1;
	for (auto b = document()->begin(); b.isValid(); b = b.next())
	{
		rowY.append(y);
		y += qRound(paper->blockBoundingRect(b).height());
	}
	rowY.append(y);
	auto b = firstVisibleBlock();
	int n = b.blockNumber();
	if (!previews.contains(n))
		scrollInset = 0;
	scrollInset = qBound(0, scrollInset, qMax(0, rowY.value(n + 1) - rowY.value(n) - 1));
	if (scrollInset)
	{
		paper->insetRow = n;
		paper->inset = scrollInset;
	}
	int page = viewport()->height() + viewportMargins().top();
	edgeBar->setPageStep(page);
	// A single arrow click must cross at least one visual line.
	int step = fontMetrics().height();
	if (b.isValid() && !previews.contains(n) && b.layout()->lineCount())
	{
		auto layout = b.layout();
		step = qMax(step, layout->lineCount() == 1 ? rowY.value(n + 1) - rowY.value(n) : qCeil(layout->lineAt(1).y()));
	}
	edgeBar->setSingleStep(step);
	edgeBar->setRange(0, qMax(0, y + int(document()->documentMargin()) - page));
	edgeBar->setValue(rowY.value(n) + scrollInset - viewportMargins().top() + qMax(0, -qRound(contentOffset().y())));
	edgeBar->setVisible(edgeBar->maximum() > 0);
	if (edgeBar->maximum() == 0 && verticalScrollBar()->value() > 0)
	{
		verticalScrollBar()->setValue(0);
		scrollInset = 0;
		paper->insetRow = -1;
		refresh.start(0);
	}
}
void Editor::scrollPixels(int y)
{
	if (scrolling || rowY.size() != document()->blockCount() + 1)
		return;
	QScopedValueRollback<bool> guard(scrolling, true);
	int n =
		qBound(0, int(std::upper_bound(rowY.begin(), rowY.end(), y) - rowY.begin()) - 1, document()->blockCount() - 1);
	auto b = document()->findBlockByNumber(n);
	int delta = y - rowY[n], line = 0;
	paper->insetRow = -1;
	scrollInset = 0;
	if (previews.contains(n))
	{
		scrollInset = delta;
		paper->insetRow = n;
		paper->inset = delta;
	}
	else
	{
		for (int i = 1; i < b.layout()->lineCount() && b.layout()->lineAt(i).y() <= delta; ++i)
			line = i;
	}
	// Qt scrolls text by whole lines. Clip the remaining fraction at
	// the viewport edge so dragging the thumb does not snap to a line.
	int clip = 0;
	if (!previews.contains(n) && b.layout()->lineCount())
		clip = qMax(0, delta - qRound(b.layout()->lineAt(line).y()));
	if (viewportMargins().top() != -clip)
		setViewportMargins(0, -clip, 0, 0);
	// Qt estimates the scrollbar maximum in source lines. Image height changes
	// do not change that count, so the native range can still be zero.
	auto inner = verticalScrollBar();
	int target = b.firstLineNumber() + line;
	if (target > inner->maximum())
		inner->setMaximum(target);
	inner->setValue(target);
	schedule();
	viewport()->update();
}

QString Editor::codeText(int start, int end) const
{
	auto b = document()->findBlockByNumber(start);
	if (editing::indentedCode(b))
	{
		QStringList lines;
		for (; b.isValid() && b.blockNumber() < end; b = b.next())
		{
			auto s = b.text();
			int length = 0;
			while (length < 4 && length < s.size() && s[length++] != '\t')
			{
			}
			lines << s.mid(length);
		}
		return lines.join('\n');
	}
	int depth = editing::depth(b.text());
	auto prefix = editing::prefix(editing::unquote(b.text(), depth));
	QStringList lines;
	for (b = b.next(); b.isValid() && b.blockNumber() < end; b = b.next())
	{
		auto s = editing::unquote(b.text(), depth);
		if (s.startsWith(prefix))
			s.remove(0, prefix.size());
		lines << s;
	}
	return lines.join('\n');
}
void Editor::runCode(int start, int end, QString lang)
{
	auto code = codeText(start, end);
	if (base.isEmpty() && (!ensureSaved || !ensureSaved()))
		return;
	if (QMessageBox::warning(this, uiText("运行代码"),
							 uiText("软件不对您的代码负责，请确保您对代码的信任，并提供环境\n\n") + lang + " · " + base,
							 QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok)
		return;
	QString ext, command;
	if (lang == "python" || lang == "py")
	{
		ext = "py";
		command = "python";
	}
	else if (lang == "c#" || lang == "cs" || lang == "csharp")
	{
		ext = "cs";
		command = "dotnet run --file";
	}
	else if (lang == "bash")
	{
		ext = "sh";
		// Git Bash runs Windows paths directly. The WSL stub at
		// System32\bash.exe expects POSIX paths and cannot open the
		// temporary script by its Windows path, so prefer Git Bash.
		auto pf = qEnvironmentVariable("ProgramFiles");
		auto gitBash = QDir::toNativeSeparators(QDir::fromNativeSeparators(pf) + "/Git/bin/bash.exe");
		command = QFileInfo::exists(gitBash) ? QString("'") + gitBash.replace("'", "''") + "'" : QString("bash");
	}
	else if (lang == "powershell" || lang == "ps1")
	{
		ext = "ps1";
		command = "powershell.exe -NoProfile -File";
	}
	else if (lang == "cmd" || lang == "batch" || lang == "bat")
	{
		ext = "cmd";
		command = "cmd.exe /d /c";
	}
	else
		return;
	auto tmp = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/script-build";
	if (!QDir().mkpath(tmp))
	{
		QMessageBox::warning(this, uiText("运行代码"), uiText("无法创建运行目录"));
		return;
	}
	QTemporaryFile script(tmp + "/camellia-XXXXXX." + ext);
	auto bytes = ext == "cmd" ? code.replace("\n", "\r\n").toUtf8() : code.toUtf8();
	if (ext == "cs" && !bytes.contains("ImplicitUsings="))
		bytes.prepend("#:property ImplicitUsings=enable\n");
	if (ext == "ps1")
		bytes.prepend("\xef\xbb\xbf");
	if (!script.open() || script.write(bytes) != bytes.size() || !script.flush())
	{
		QMessageBox::warning(this, uiText("运行代码"), uiText("无法写入临时脚本。"));
		return;
	}
	script.close();
#ifdef _WIN32
	auto name = QDir::toNativeSeparators(script.fileName()).replace("'", "''");
	QString launch =
		"$f='" + name + "'; try { & " + command + " $f } finally { Remove-Item -LiteralPath $f; cmd.exe /d /c pause }";
	auto encoded = QByteArray(reinterpret_cast<const char *>(launch.utf16()), launch.size() * 2).toBase64();
	QProcess shell;
	shell.setProgram(qEnvironmentVariable("SystemRoot") + "/System32/WindowsPowerShell/v1.0/powershell.exe");
	shell.setArguments({"-NoProfile", "-EncodedCommand", QString::fromLatin1(encoded)});
	{
		auto env = QProcessEnvironment::systemEnvironment();
		for (auto key : {"TMP", "TEMP", "TMPDIR"})
			env.insert(key, QDir::toNativeSeparators(tmp));
		env.insert("PYTHONPYCACHEPREFIX", tmp + "/python");
		env.insert("DOTNET_CLI_TELEMETRY_OPTOUT", "1");
		shell.setProcessEnvironment(env);
	}
	shell.setWorkingDirectory(base);
	shell.setCreateProcessArgumentsModifier(
		[](QProcess::CreateProcessArguments *a)
		{
			a->flags = (a->flags & ~(CREATE_NO_WINDOW | DETACHED_PROCESS)) | CREATE_NEW_CONSOLE;
			a->startupInfo->dwFlags &= ~(STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW);
		});
#else
	if (ext == "cmd")
	{
		QMessageBox::warning(this, uiText("运行代码"), uiText("Ubuntu 不支持 Windows 批处理"));
		return;
	}
	QProcess shell;
	shell.setWorkingDirectory(base);
	shell.setProgram("x-terminal-emulator");
	QStringList args{"-e",		 "bash",
					 "-c",		 R"(f=$1; shift; "$@" "$f"; rm -f -- "$f"; read -rp 'Enter...')",
					 "camellia", script.fileName()};
	if (ext == "cs")
		args << "dotnet" << "run" << "--file";
	else
		args << (ext == "py" ? "python3" : ext == "ps1" ? "pwsh" : "bash");
	shell.setArguments(args);
#endif
	if (shell.startDetached())
		script.setAutoRemove(false);
	else
		QMessageBox::warning(this, uiText("运行代码"), uiText("无法启动控制台。"));
}
