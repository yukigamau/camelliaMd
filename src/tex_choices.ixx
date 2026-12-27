module;
#include <QtWidgets/QtWidgets>
#include <md4c.h>

export module cam.ui:tex_choices;
import cam.markdown;
export import :tex_marks;

export {
	namespace texmarks
	{
		inline bool inFormula(QTextCursor cursor, int from)
		{
			auto b = cursor.block();
			auto line = b.text();
			// Probe the parser copy so an unfinished command (even a lone slash)
			// cannot escape the closing delimiter. Leave document offsets intact.
			QString token = "camelliaCursor";
			while (line.contains(token))
				token += 'Z';
			line.replace(from, cursor.positionInBlock() - from, token);
			for (auto &event : cam::parse(normalize(line).toStdString()))
				if (event.kind == cam::Event::content && event.type == MD_TEXT_LATEXMATH &&
					event.value.find(token.toStdString()) != std::string::npos)
					return true;

			// Multiline display math follows the editor's fence rules.
			int first = qMax(0, b.blockNumber() - 256);
			for (auto start = b; start.isValid() && start.blockNumber() >= first; start = start.previous())
			{
				if (start.userState() > 0 || start.previous().userState() > 0)
					break;
				auto s = start.text().trimmed();
				if (s.startsWith("\\["))
				{
					auto end = display(start);
					return end.isValid() && end.blockNumber() >= b.blockNumber() &&
						   (end != b || closing(line, ']', from) >= from);
				}
				if (s == "$$")
				{
					int parity = 0;
					for (auto prev = start.previous(); prev.isValid(); prev = prev.previous())
						if (prev.userState() <= 0 && prev.previous().userState() <= 0 && prev.text().trimmed() == "$$")
							parity ^= 1;
					if (parity)
						return false;
					for (auto tail = b.next(); tail.isValid() && tail.blockNumber() - start.blockNumber() <= 256;
						 tail = tail.next())
					{
						if (tail.userState() > 0)
							break;
						if (tail.text().trimmed() == "$$")
							return true;
					}
					return false;
				}
			}
			return false;
		}
		inline const QStringList commands =
			QStringLiteral(
				"frac dfrac tfrac sqrt sum prod int iint iiint oint lim infty partial nabla "
				"alpha beta gamma delta epsilon varepsilon zeta eta theta vartheta iota kappa lambda mu nu xi "
				"pi varpi rho varrho sigma varsigma tau upsilon phi varphi chi psi omega "
				"Gamma Delta Theta Lambda Xi Pi Sigma Upsilon Phi Psi Omega "
				"sin cos tan cot sec csc arcsin arccos arctan sinh cosh tanh log ln exp det dim max min sup inf "
				"pm mp times div cdot cdots ldots vdots ddots circ ast star otimes oplus "
				"le leq ge geq neq approx sim simeq equiv propto in notin subset subseteq supset supseteq "
				"cap cup bigcap bigcup emptyset forall exists neg land lor perp parallel angle "
				"to mapsto rightarrow leftarrow leftrightarrow Rightarrow Leftarrow Leftrightarrow implies iff "
				"left right big Big langle rangle lvert rvert lVert rVert "
				"hat widehat bar vec dot ddot tilde widetilde overline underline overbrace underbrace "
				"begin end text mathrm mathbf mathit mathbb mathcal mathsf mathfrak boldsymbol operatorname "
				"binom displaystyle limits nolimits quad qquad hspace vspace")
				.split(' ');
	} // namespace texmarks
}
