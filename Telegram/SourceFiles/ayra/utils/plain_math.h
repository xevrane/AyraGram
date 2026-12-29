// This file is part of AyraGram Desktop.
//
// Formulas and tables as normal text, for the accounts that
// can't send them as a rich message.
#pragma once

#include <QtCore/QHash>
#include <QtCore/QString>

#include <optional>
#include <vector>

namespace Ayra::PlainMath {

[[nodiscard]] inline std::optional<QString> Raised(const QString &text) {
	static const auto from = u"0123456789+-=()ni"_q;
	static const auto to = u"⁰¹²³⁴⁵⁶⁷⁸⁹⁺⁻⁼⁽⁾ⁿⁱ"_q;
	auto result = QString();
	for (const auto ch : text) {
		const auto index = from.indexOf(ch);
		if (index < 0) {
			return std::nullopt;
		}
		result.append(to[index]);
	}
	return result;
}

[[nodiscard]] inline std::optional<QString> Lowered(const QString &text) {
	static const auto from = u"0123456789+-=()aeoxijkmnt"_q;
	static const auto to = u"₀₁₂₃₄₅₆₇₈₉₊₋₌₍₎ₐₑₒₓᵢⱼₖₘₙₜ"_q;
	auto result = QString();
	for (const auto ch : text) {
		const auto index = from.indexOf(ch);
		if (index < 0) {
			return std::nullopt;
		}
		result.append(to[index]);
	}
	return result;
}

[[nodiscard]] inline const QHash<QString, QString> &Symbols() {
	static const auto result = QHash<QString, QString>{
		{ u"alpha"_q, u"α"_q }, { u"beta"_q, u"β"_q },
		{ u"gamma"_q, u"γ"_q }, { u"delta"_q, u"δ"_q },
		{ u"epsilon"_q, u"ε"_q }, { u"varepsilon"_q, u"ε"_q },
		{ u"zeta"_q, u"ζ"_q }, { u"eta"_q, u"η"_q },
		{ u"theta"_q, u"θ"_q }, { u"iota"_q, u"ι"_q },
		{ u"kappa"_q, u"κ"_q }, { u"lambda"_q, u"λ"_q },
		{ u"mu"_q, u"μ"_q }, { u"nu"_q, u"ν"_q },
		{ u"xi"_q, u"ξ"_q }, { u"pi"_q, u"π"_q },
		{ u"rho"_q, u"ρ"_q }, { u"sigma"_q, u"σ"_q },
		{ u"tau"_q, u"τ"_q }, { u"phi"_q, u"φ"_q },
		{ u"varphi"_q, u"φ"_q }, { u"chi"_q, u"χ"_q },
		{ u"psi"_q, u"ψ"_q }, { u"omega"_q, u"ω"_q },
		{ u"Gamma"_q, u"Γ"_q }, { u"Delta"_q, u"Δ"_q },
		{ u"Theta"_q, u"Θ"_q }, { u"Lambda"_q, u"Λ"_q },
		{ u"Xi"_q, u"Ξ"_q }, { u"Pi"_q, u"Π"_q },
		{ u"Sigma"_q, u"Σ"_q }, { u"Phi"_q, u"Φ"_q },
		{ u"Psi"_q, u"Ψ"_q }, { u"Omega"_q, u"Ω"_q },
		{ u"sum"_q, u"∑"_q }, { u"prod"_q, u"∏"_q },
		{ u"int"_q, u"∫"_q }, { u"oint"_q, u"∮"_q },
		{ u"partial"_q, u"∂"_q }, { u"nabla"_q, u"∇"_q },
		{ u"infty"_q, u"∞"_q }, { u"times"_q, u"×"_q },
		{ u"cdot"_q, u"·"_q }, { u"div"_q, u"÷"_q },
		{ u"pm"_q, u"±"_q }, { u"mp"_q, u"∓"_q },
		{ u"leq"_q, u"≤"_q }, { u"le"_q, u"≤"_q },
		{ u"geq"_q, u"≥"_q }, { u"ge"_q, u"≥"_q },
		{ u"neq"_q, u"≠"_q }, { u"ne"_q, u"≠"_q },
		{ u"approx"_q, u"≈"_q }, { u"equiv"_q, u"≡"_q },
		{ u"sim"_q, u"∼"_q }, { u"propto"_q, u"∝"_q },
		{ u"to"_q, u"→"_q }, { u"rightarrow"_q, u"→"_q },
		{ u"leftarrow"_q, u"←"_q }, { u"Rightarrow"_q, u"⇒"_q },
		{ u"Leftrightarrow"_q, u"⇔"_q }, { u"implies"_q, u"⇒"_q },
		{ u"iff"_q, u"⇔"_q }, { u"in"_q, u"∈"_q },
		{ u"notin"_q, u"∉"_q }, { u"subset"_q, u"⊂"_q },
		{ u"subseteq"_q, u"⊆"_q }, { u"cup"_q, u"∪"_q },
		{ u"cap"_q, u"∩"_q }, { u"emptyset"_q, u"∅"_q },
		{ u"forall"_q, u"∀"_q }, { u"exists"_q, u"∃"_q },
		{ u"neg"_q, u"¬"_q }, { u"land"_q, u"∧"_q },
		{ u"lor"_q, u"∨"_q }, { u"angle"_q, u"∠"_q },
		{ u"circ"_q, u"°"_q }, { u"degree"_q, u"°"_q },
		{ u"ldots"_q, u"…"_q }, { u"dots"_q, u"…"_q },
		{ u"cdots"_q, u"⋯"_q }, { u"hbar"_q, u"ℏ"_q },
		{ u"quad"_q, u"  "_q }, { u"qquad"_q, u"    "_q },
		{ u"left"_q, QString() }, { u"right"_q, QString() },
		{ u"limits"_q, QString() }, { u"displaystyle"_q, QString() },
		{ u"sin"_q, u"sin"_q }, { u"cos"_q, u"cos"_q },
		{ u"tan"_q, u"tan"_q }, { u"cot"_q, u"cot"_q },
		{ u"log"_q, u"log"_q }, { u"ln"_q, u"ln"_q },
		{ u"exp"_q, u"exp"_q }, { u"lim"_q, u"lim"_q },
		{ u"max"_q, u"max"_q }, { u"min"_q, u"min"_q },
		{ u"det"_q, u"det"_q }, { u"mod"_q, u"mod"_q },
	};
	return result;
}

class Parser final {
public:
	explicit Parser(const QString &tex) : _tex(tex) {
	}

	[[nodiscard]] std::optional<QString> parse() {
		auto result = sequence(false);
		return _failed ? std::nullopt : std::make_optional(result);
	}

private:
	static constexpr auto kMaxDepth = 32;

	[[nodiscard]] bool finished() const {
		return _failed || (_at >= _tex.size());
	}

	[[nodiscard]] QString sequence(bool group) {
		auto result = QString();
		if (++_depth > kMaxDepth) {
			_failed = true;
		}
		while (!finished()) {
			if (_tex[_at] == '}') {
				if (group) {
					++_at;
					--_depth;
					return result;
				}
				_failed = true;
				break;
			}
			result.append(atom());
		}
		if (group) {
			_failed = true; // No closing brace.
		}
		--_depth;
		return result;
	}

	[[nodiscard]] QString argument() {
		while (!finished() && _tex[_at].isSpace()) {
			++_at;
		}
		if (finished()) {
			_failed = true;
			return QString();
		}
		return atom();
	}

	[[nodiscard]] static QString Wrapped(const QString &text) {
		if (text.size() == 1) {
			return text;
		}
		for (const auto ch : text) {
			if (!ch.isLetterOrNumber()) {
				return '(' + text + ')';
			}
		}
		return text;
	}

	[[nodiscard]] QString atom() {
		const auto ch = _tex[_at++];
		if (ch == '{') {
			return sequence(true);
		} else if (ch == '^' || ch == '_') {
			const auto text = argument();
			const auto small = (ch == '^') ? Raised(text) : Lowered(text);
			return small ? *small : (ch + Wrapped(text));
		} else if (ch == '&') {
			return u" "_q;
		} else if (ch != '\\') {
			return ch.isSpace() ? u" "_q : QString(ch);
		} else if (finished()) {
			_failed = true;
			return QString();
		}
		if (!_tex[_at].isLetter()) {
			const auto next = _tex[_at++];
			return (next == '\\')
				? u"\n"_q
				: (next == '!')
				? QString()
				: (next == ',' || next == ';' || next == ':')
				? u" "_q
				: QString(next);
		}
		auto name = QString();
		while (_at < _tex.size() && _tex[_at].isLetter()) {
			name.append(_tex[_at++]);
		}
		if (name == u"frac"_q || name == u"dfrac"_q || name == u"tfrac"_q) {
			const auto top = argument();
			const auto bottom = argument();
			return Wrapped(top) + '/' + Wrapped(bottom);
		} else if (name == u"sqrt"_q) {
			if (_at < _tex.size() && _tex[_at] == '[') {
				_failed = true;
				return QString();
			}
			return u"√"_q + Wrapped(argument());
		} else if (name == u"text"_q
			|| name == u"mathrm"_q
			|| name == u"mathbf"_q
			|| name == u"mathit"_q
			|| name == u"operatorname"_q) {
			return argument();
		}
		const auto i = Symbols().constFind(name);
		if (i == Symbols().cend()) {
			_failed = true;
			return QString();
		}
		return *i;
	}

	const QString &_tex;
	int _at = 0;
	int _depth = 0;
	bool _failed = false;

};

// The formula itself, if there is something we can't write as text.
[[nodiscard]] inline QString FromTex(const QString &tex) {
	const auto result = Parser(tex).parse();
	return (result && !result->trimmed().isEmpty())
		? result->trimmed()
		: tex.trimmed();
}

[[nodiscard]] inline QString Table(std::vector<std::vector<QString>> rows) {
	auto widths = std::vector<int>();
	for (auto &row : rows) {
		if (widths.size() < row.size()) {
			widths.resize(row.size());
		}
		for (auto i = 0; i != int(row.size()); ++i) {
			row[i] = row[i].simplified();
			widths[i] = std::max(widths[i], int(row[i].size()));
		}
	}
	auto lines = QStringList();
	for (const auto &row : rows) {
		auto cells = QStringList();
		for (auto i = 0; i != int(widths.size()); ++i) {
			cells.push_back((i < int(row.size()) ? row[i] : QString())
				.leftJustified(widths[i]));
		}
		lines.push_back(cells.join(u" │ "_q));
		if (lines.size() == 1 && rows.size() > 1) {
			auto parts = QStringList();
			for (const auto width : widths) {
				parts.push_back(QString(width, QChar(0x2500)));
			}
			lines.push_back(parts.join(u"─┼─"_q));
		}
	}
	return lines.join('\n');
}

} // namespace Ayra::PlainMath
