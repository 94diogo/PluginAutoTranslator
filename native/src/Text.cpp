#include "PCH.h"

#include "Text.h"
#include "Polish.h"

#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>

namespace mcmat::text
{
	namespace
	{
		// Decodes one code point; returns 0 at the end and U+FFFD on a bad byte.
		char32_t Next(std::string_view a_text, std::size_t& a_pos)
		{
			if (a_pos >= a_text.size()) {
				return 0;
			}
			const auto b0 = static_cast<unsigned char>(a_text[a_pos]);
			if (b0 < 0x80) {
				++a_pos;
				return b0;
			}
			int        extra = 0;
			char32_t   cp = 0;
			char32_t   minimum = 0;
			if ((b0 & 0xE0) == 0xC0) {
				extra = 1, cp = b0 & 0x1F, minimum = 0x80;
			} else if ((b0 & 0xF0) == 0xE0) {
				extra = 2, cp = b0 & 0x0F, minimum = 0x800;
			} else if ((b0 & 0xF8) == 0xF0) {
				extra = 3, cp = b0 & 0x07, minimum = 0x10000;
			} else {
				++a_pos;
				return 0xFFFD;
			}
			if (a_pos + static_cast<std::size_t>(extra) >= a_text.size()) {
				a_pos = a_text.size();
				return 0xFFFD;
			}
			for (int i = 1; i <= extra; ++i) {
				const auto b = static_cast<unsigned char>(a_text[a_pos + i]);
				if ((b & 0xC0) != 0x80) {
					++a_pos;
					return 0xFFFD;
				}
				cp = (cp << 6) | (b & 0x3F);
			}
			a_pos += static_cast<std::size_t>(extra) + 1;
			if (cp < minimum || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
				return 0xFFFD;
			}
			return cp;
		}

		bool IsAsciiLetter(char32_t a_cp)
		{
			return (a_cp >= U'a' && a_cp <= U'z') || (a_cp >= U'A' && a_cp <= U'Z');
		}

		const std::unordered_set<std::string_view>& EnglishWords()
		{
			static const std::unordered_set<std::string_view> words{
				"the", "of", "to", "and", "in", "is", "it", "you", "that", "for", "on", "with", "this",
				"be", "at", "by", "not", "or", "from", "will", "can", "if", "when", "all", "your", "are",
				"was", "has", "have", "an", "which", "their", "they", "but", "only", "any", "each",
				"than", "then", "into", "more", "less", "most", "after", "before", "while", "during",
				"how", "what", "should", "would", "may", "must", "does", "yes", "off",
				"enable", "enables", "enabled", "disable", "disables", "disabled", "show", "shows", "hide",
				"hides", "set", "sets", "use", "uses", "used", "using", "default", "defaults", "option",
				"options", "setting", "settings", "toggle", "toggles", "reset", "mode", "allow", "allows",
				"allowed", "chance", "value", "values", "time", "times", "level", "levels", "player",
				"follower", "followers", "damage", "health", "weapon", "weapons", "armor", "spell",
				"spells", "item", "items", "key", "hotkey", "hotkeys", "button", "menu", "page", "debug",
				"general", "current", "maximum", "minimum", "max", "min", "amount", "number", "rate",
				"speed", "distance", "range", "delay", "seconds", "minutes", "hours", "days", "none",
				"other", "others", "select", "selected", "change", "changes", "changed", "remove",
				"removes", "add", "adds", "new", "old", "save", "load", "start", "stop", "update",
				"install", "uninstall", "version", "mod", "mods", "game", "combat", "enemy", "enemies",
				"gold", "skill", "skills", "perk", "perks", "magic", "also", "will", "these", "those",
				"between", "without", "within", "about", "there", "here", "every", "always", "never",
				"click", "press", "pressed", "hold", "open", "close", "choose", "apply", "applies",
				"requires", "require", "required", "warning", "note", "please", "want", "need", "make",
				"makes", "get", "gets", "give", "gives", "take", "takes", "keep", "keeps", "them", "its",
				"his", "her", "who", "one", "two", "both", "same", "such", "very", "just", "even",
				"being", "been", "were", "out", "up", "down", "over", "under", "through", "until",
			};
			return words;
		}

		const std::unordered_set<std::string_view>& PortugueseWords()
		{
			// Words that are not English words too ("a", "as", "do", "no" stay out).
			static const std::unordered_set<std::string_view> words{
				"de", "da", "dos", "das", "para", "que", "nao", "uma", "em", "na", "nos", "nas",
				"aos", "por", "pelo", "pela", "seu", "sua", "seus", "suas", "ou", "um", 
				"quando", "mais", "menos", "todos", "todas", "este", "esta", "esse", "essa", "isso",
				"sem", "como", "entre", "apenas", "ativar", "ativa", "ativado",
				"ativada", "desativar", "desativa", "desativado", "desativada", "habilitar", "habilita",
				"habilitado", "desabilitar", "desabilitado", "mostrar", "mostra", "ocultar", "exibir",
				"exibe", "usar", "usa", "definir", "opcao", "opcoes", "configuracao",
				"configuracoes", "geral", "padrao", "tecla", "teclas", "atalho", "nivel", "dano",
				"vida", "jogador", "seguidor", "seguidores", "itens", "arma", "armas", "armadura",
				"magia", "magias", "feitico", "feiticos", "inimigo", "inimigos", "valor", "tempo",
				"segundos", "minutos", "horas", "dias", "nenhum", "nenhuma", "ligado",
				"desligado", "salvar", "carregar", "remover", "adicionar", "novo", "aviso",
				"voce", "sera", "esta", "estao", "pode", "podem", "deve", "tambem", "ja",
				"quantidade", "velocidade", "distancia", "ouro", "pericia", "pericias",
				"pagina", "depuracao", "atual", "maximo", "minimo", "selecionar", "alterar",
				"muda", "mudar", "requer", "precisa", "sempre", "nunca", "cada", "outro", "outros",
				"peso", "limite", "carga", "bolsa", "pocao", "pocoes", "funcao", "classe", "venda",
			};
			return words;
		}

		const std::unordered_set<std::string_view>& SpanishWords()
		{
			// Words that are not English words too, nor names English menus carry
			// ("a", "no", "me", "general", "son", "usa", "el", "la" stay out), nor
			// abbreviations English menus use ("ESO", "LOS", "Del", "hay").
			static const std::unordered_set<std::string_view> words{
				"de", "para", "que", "por", "cuando", "menos", "todos", "todas", "este", "esta",
				"estos", "estas", "como", "entre", "activar", "activa",
				"activado", "activada", "desactivar", "desactivado", "desactivada", "habilitar",
				"habilitado", "deshabilitar", "deshabilitado", "mostrar", "muestra", "ocultar", "usar",
				"opcion", "opciones", "configuracion", "ajustes", "predeterminado", "tecla", "teclas",
				"atajo", "nivel", "dano", "salud", "jugador", "seguidor", "seguidores", "objetos", "arma",
				"armas", "armadura", "magia", "hechizo", "hechizos", "enemigo", "enemigos",
				"tiempo", "segundos", "minutos", "horas", "dias", "ninguno", "ninguna", "encendido",
				"apagado", "guardar", "cargar", "quitar", "eliminar", "anadir", "nuevo", "aviso",
				"advertencia", "usted", "puede", "pueden", "debe", "tambien", "cantidad",
				"velocidad", "distancia", "habilidad", "habilidades", "pagina", "depuracion",
				"maximo", "minimo", "seleccionar", "cambiar", "requiere", "necesita", "siempre",
				"nunca", "cada", "otro", "otros", "limite", "pocion", "pociones",
				"funcion", "venta", "aguante",
			};
			return words;
		}

		const std::unordered_set<std::string_view>& FrenchWords()
		{
			// French players only, folded (accents dropped). Words English, Portuguese, Spanish
			// and Italian do not share ("les", "pas", "pour", "chez", "temps", "une" stay out).
			static const std::unordered_set<std::string_view> words{
				"avec", "dans", "vous", "votre", "nous", "sont", "cette", "lorsque", "peut", "peuvent",
				"doit", "etre", "tous", "toutes", "chaque", "leur", "leurs", "ainsi", "aussi", "apres",
				"selon", "depuis", "plusieurs", "moins", "beaucoup", "seulement", "souvent", "toujours",
				"autre", "autres", "celui", "ceux", "quelque", "quelques", "afin", "desormais",
				"parametres", "parametre", "activer", "desactiver", "activee", "desactivee", "afficher",
				"masquer", "utiliser", "permet", "joueur", "joueurs", "degats", "armure", "ennemi",
				"ennemis", "secondes", "heures", "jours", "aucun", "aucune", "sauvegarder", "supprimer",
				"ajouter", "avertissement", "vitesse", "raccourci", "compagnon", "compagnons", "suiveur",
				"suiveurs", "objets", "quantite", "choisir", "selectionner", "necessite", "poids",
				"fonction", "fenetre", "defaut", "actuel", "actuelle", "requis", "requise", "requises",
				"faut", "sauvegarde", "activees", "desactivees",
			};
			return words;
		}

		const std::unordered_set<std::string_view>& ItalianWords()
		{
			// Italian players only: an Italian translation pack written into the English
			// files must not go through the English model. Words that are not English
			// words too, nor names or abbreviations English menus carry ("non", "per", "salute", "alla",
			// "con", "solo", "ore", "il", "dal", "nel" stay out).
			static const std::unordered_set<std::string_view> words{
				"di", "della", "delle", "dello", "degli", "nella", "nelle", "sulla", "alle",
				"agli", "dalla", "gli", "che", "sono", "questo", "questa", "questi", "queste", "quello",
				"quella", "anche", "ogni", "piu", "meno", "tutti", "tutte", "attiva", "attivare",
				"attivato", "attivata", "disattiva", "disattivare", "disattivato", "disattivata",
				"abilita", "abilitare", "abilitato", "disabilita", "disabilitare", "disabilitato",
				"mostra", "mostrare", "nascondi", "impostazioni", "impostazione", "predefinito", "tasto",
				"tasti", "livello", "danno", "giocatore", "seguace", "seguaci", "oggetti",
				"oggetto", "armi", "armatura", "incantesimo", "incantesimi", "nemico", "nemici",
				"secondi", "minuti", "giorni", "nessuno", "nessuna", "acceso", "spento", "salva",
				"salvare", "caricare", "rimuovi", "rimuovere", "aggiungi", "aggiungere", "nuovo",
				"avviso", "attenzione", "puoi", "puo", "possono", "devono", "quantita", "velocita",
				"distanza", "attuale", "massimo", "seleziona", "selezionare", "cambia", "cambiare",
				"richiede", "altro", "altri", "pozione", "pozioni", "funzione", "vendita", "essere",
				"viene", "vengono", "molto", "troppo", "dopo", "sinistra", "destra", "vigore",
				"senza", "valore", "durata", "consente", "permette", "mentre",
			};
			return words;
		}

		// Folds an accented Latin letter to its base letter, lower case; 0 if not Latin.
		char Fold(char32_t a_cp)
		{
			if (IsAsciiLetter(a_cp)) {
				return static_cast<char>(a_cp | 0x20);
			}
			switch (a_cp) {
			case U'à': case U'á': case U'â': case U'ã': case U'ä': case U'À': case U'Á': case U'Â': case U'Ã': case U'Ä':
				return 'a';
			case U'è': case U'é': case U'ê': case U'ë': case U'È': case U'É': case U'Ê': case U'Ë':
				return 'e';
			case U'ì': case U'í': case U'î': case U'ï': case U'Ì': case U'Í': case U'Î': case U'Ï':
				return 'i';
			case U'ò': case U'ó': case U'ô': case U'õ': case U'ö': case U'Ò': case U'Ó': case U'Ô': case U'Õ': case U'Ö':
				return 'o';
			case U'ù': case U'ú': case U'û': case U'ü': case U'Ù': case U'Ú': case U'Û': case U'Ü':
				return 'u';
			case U'ç': case U'Ç':
				return 'c';
			case U'ñ': case U'Ñ':
				return 'n';
			default:
				return 0;
			}
		}

		void Append(std::string& a_out, char32_t a_cp)
		{
			if (a_cp < 0x80) {
				a_out += static_cast<char>(a_cp);
			} else if (a_cp < 0x800) {
				a_out += static_cast<char>(0xC0 | (a_cp >> 6));
				a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
			} else if (a_cp < 0x10000) {
				a_out += static_cast<char>(0xE0 | (a_cp >> 12));
				a_out += static_cast<char>(0x80 | ((a_cp >> 6) & 0x3F));
				a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
			} else {
				a_out += static_cast<char>(0xF0 | (a_cp >> 18));
				a_out += static_cast<char>(0x80 | ((a_cp >> 12) & 0x3F));
				a_out += static_cast<char>(0x80 | ((a_cp >> 6) & 0x3F));
				a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
			}
		}

		// The {..}, %x and $ tokens of a text, in order of appearance.
		std::vector<std::string> Tokens(std::string_view a_text)
		{
			std::vector<std::string> tokens;
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				const char c = a_text[i];
				if (c == '{') {
					const auto end = a_text.find('}', i);
					if (end != std::string_view::npos && end - i <= 12) {
						tokens.emplace_back(a_text.substr(i, end - i + 1));
						i = end;
					}
				} else if (c == '%') {
					std::size_t j = i + 1;
					while (j < a_text.size() && (std::isdigit(static_cast<unsigned char>(a_text[j])) || a_text[j] == '.')) {
						++j;
					}
					if (j < a_text.size() && std::isalpha(static_cast<unsigned char>(a_text[j]))) {
						tokens.emplace_back(a_text.substr(i, j - i + 1));
						i = j;
					} else {
						tokens.emplace_back("%");
					}
				} else if (c == '$') {
					tokens.emplace_back("$");
				}
			}
			std::ranges::sort(tokens);
			return tokens;
		}
	}

	Tally& Tally::operator+=(const Tally& a_rhs)
	{
		asciiLetters += a_rhs.asciiLetters;
		latinExtended += a_rhs.latinExtended;
		cyrillic += a_rhs.cyrillic;
		kana += a_rhs.kana;
		cjk += a_rhs.cjk;
		hangul += a_rhs.hangul;
		words += a_rhs.words;
		englishHits += a_rhs.englishHits;
		portugueseHits += a_rhs.portugueseHits;
		spanishHits += a_rhs.spanishHits;
		latinHits += a_rhs.latinHits;
		italianHits += a_rhs.italianHits;
		frenchHits += a_rhs.frenchHits;
		frMarks += a_rhs.frMarks;
		ptOnly += a_rhs.ptOnly;
		esOnly += a_rhs.esOnly;
		itOnly += a_rhs.itOnly;
		ptMarks += a_rhs.ptMarks;
		esMarks += a_rhs.esMarks;
		itMarks += a_rhs.itMarks;
		kanaOnly += a_rhs.kanaOnly;
		zhMarks += a_rhs.zhMarks;
		jaMarks += a_rhs.jaMarks;
		tradMarks += a_rhs.tradMarks;
		return *this;
	}

	bool ValidUtf8(std::string_view a_text)
	{
		std::size_t pos = 0;
		while (pos < a_text.size()) {
			if (Next(a_text, pos) == 0xFFFD) {
				return false;
			}
		}
		return true;
	}

	Tally Count(std::string_view a_text)
	{
		Tally       tally;
		std::string word;
		bool        inTag = false;
		bool        prefix = false;  // the word is "de" in "de-equip": English, whatever the lists say
		const auto  flush = [&]() {
			if (word.empty()) {
				return;
			}
			++tally.words;
			if (EnglishWords().contains(word)) {
				++tally.englishHits;
			}
			if (PortugueseWords().contains(word)) {
				++tally.portugueseHits;
			}
			if (SpanishWords().contains(word)) {
				++tally.spanishHits;
			}
			if (!prefix && FrenchWords().contains(word)) {
				++tally.frenchHits;
			}
			// Once per word, and not the Portuguese words English uses too.
			if (!prefix && (PortugueseWords().contains(word) || SpanishWords().contains(word)) && word != "tempo" && word != "valor") {
				++tally.latinHits;
			} else if (!prefix && ItalianWords().contains(word)) {
				++tally.italianHits;  // added to latinHits for Italian players only
			}
			// Words the three languages share in fact, though only one list has them
			// ("sempre", "salvar", "guardar"), and "ja" from names like Ja'Kha'jay.
			static const std::unordered_set<std::string> shared{ "tempo", "valor", "usa", "da", "nos", "dos", "vida", "carga", "peso",
				"bolsa", "salvar", "definir", "alterar", "deve", "sempre", "classe", "sua", "estas", "guardar", "apagado", "ajustes",
				"eliminar", "acceso", "cambia", "salva", "ja", "habilidades" };
			// Common words one language alone writes, beside the lists (for this count only).
			static const std::unordered_set<std::string> ptMore{ "ele", "eles", "ela", "elas", "esses", "essas", "isso", "nao", "voce",
				"seu", "seus", "ficam", "fica", "muito", "depois", "entao", "ainda", "sem" };
			static const std::unordered_set<std::string> esMore{ "pero", "usted", "puede", "muy", "ahora", "cuando", "despues", "hay", "ese" };
			static const std::unordered_set<std::string> itMore{ "gli", "della", "degli", "delle", "questo", "questa", "sono", "anche", "molto",
				"dopo" };
			if (!prefix && !shared.contains(word)) {
				const bool pt = PortugueseWords().contains(word) || ptMore.contains(word);
				const bool es = SpanishWords().contains(word) || esMore.contains(word);
				const bool it = ItalianWords().contains(word) || itMore.contains(word);
				tally.ptOnly += pt && !es && !it;
				tally.esOnly += es && !pt && !it;
				tally.itOnly += it && !pt && !es;
			}
			prefix = false;
			word.clear();
		};

		std::size_t pos = 0;
		while (pos < a_text.size()) {
			const char32_t cp = Next(a_text, pos);
			if (cp == U'<') {
				// A tag only if it closes soon: "Damage < 50" is plain text.
				const auto close = a_text.find('>', pos);
				if (close != std::string_view::npos && close - pos <= 200) {
					inTag = true;
				}
				flush();
				continue;
			}
			if (cp == U'>') {
				inTag = false;
				continue;
			}
			if (inTag) {
				continue;  // tag names and attributes are not text
			}
			if (const char folded = Fold(cp); folded != 0) {
				static constexpr std::u32string_view ptOwn = U"ãõçêâôÃÕÇÊÂÔ", itOwn = U"èìòùÈÌÒÙ";
				if (ptOwn.find(cp) != std::u32string_view::npos) {
					++tally.ptMarks;
				} else if (cp == U'ñ' || cp == U'Ñ') {
					++tally.esMarks;
				} else if (itOwn.find(cp) != std::u32string_view::npos) {
					++tally.itMarks;
				}
				if (cp == U'ë' || cp == U'Ë' || cp == U'î' || cp == U'Î' || cp == U'û' || cp == U'Û' || cp == U'œ' || cp == U'Œ' || cp == U'ÿ' || cp == U'Ÿ') {
					++tally.frMarks;
				}
				word += folded;
				if (IsAsciiLetter(cp)) {
					++tally.asciiLetters;
				} else {
					++tally.latinExtended;
				}
				continue;
			}
			prefix = !word.empty() && cp == U'-' && pos < a_text.size() && IsAsciiLetter(static_cast<unsigned char>(a_text[pos]));
			flush();
			if (cp == U'¿' || cp == U'¡') {
				++tally.esMarks;
			}
			if (cp >= 0x0400 && cp <= 0x052F) {
				++tally.cyrillic;
			} else if ((cp >= 0x3040 && cp <= 0x30FF) || (cp >= 0x31F0 && cp <= 0x31FF)) {
				++tally.kana;
				if (cp != 0x30FB && cp != 0x30FC) {
					++tally.kanaOnly;
				}
			} else if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF)) {
				++tally.cjk;
				// Menu characters only Simplified Chinese writes, the Japanese forms
				// Chinese writes otherwise, and traditional forms.
				static constexpr std::u32string_view zh = U"们这个说时启敌设认让给还进发开关动务级战击伤杀显选择项键钮页难话语种类态应单图标颜输减护剑药锻炼钱财经验专长队从";
				static constexpr std::u32string_view trad = U"這們說關戰鬥擊顯擇應單圖顏劍藥經驗專從樣氣變讓發啟寶錢鍊會隨";
				static constexpr std::u32string_view ja = U"関戦闘撃顕択応単図顔剣薬錬経験専従効様気変";
				if (zh.find(cp) != std::u32string_view::npos) {
					++tally.zhMarks;
				}
				if (ja.find(cp) != std::u32string_view::npos) {
					++tally.jaMarks;
				}
				if (trad.find(cp) != std::u32string_view::npos) {
					++tally.tradMarks;
				}
			} else if ((cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0x3130 && cp <= 0x318F)) {
				++tally.hangul;
			}
		}
		flush();
		return tally;
	}

	std::string LowerAscii(std::string_view a_text)
	{
		std::string lower(a_text);
		for (auto& ch : lower) {
			if (ch >= 'A' && ch <= 'Z') {
				ch = static_cast<char>(ch | 0x20);
			}
		}
		return lower;
	}

	// The 1.2 decision, unchanged: English text to the player's language (and, for
	// English players, Russian, Chinese and Korean to English).
	std::string_view PickFromEnglish(std::string_view a_text, Lang a_target, const Tally& a_context)
	{
		if (a_text.size() > 1500 || !ValidUtf8(a_text)) {
			return {};
		}
		const Tally t = Count(a_text);

		if (a_target == Lang::kEnglish) {
			// English players: Russian, Chinese and Korean are the usual other source languages.
			if (t.kana > 0) {
				return {};
			}
			if (t.cyrillic >= 2 && t.cjk == 0 && t.hangul == 0) {
				return "ru-en"sv;
			}
			if (t.cjk >= 2 && t.cyrillic == 0 && t.hangul == 0) {
				return "zh-en"sv;
			}
			// Korean may carry a few Chinese characters (hanja) among the hangul.
			if (t.hangul >= 2 && t.cyrillic == 0 && t.hangul > t.cjk) {
				return "ko-en"sv;
			}
			return {};
		}

		// Every other target translates from English only: plain Latin letters.
		if (t.asciiLetters < 2 || t.cyrillic > 0 || t.kana > 0 || t.cjk > 0 || t.hangul > 0 || t.latinExtended > 0) {
			return {};
		}
		// One word alone gives the model nothing to go on ("Apply" comes back as
		// a job application) and is often a name. Those come from the word list
		// shipped with the mod, or stay as they are.
		if (t.words < 2) {
			// A plain dictionary-looking word still goes ("Farms", "Skin"); an
			// identifier ("bUseFilmicCurve", "fSpeed_2") or a short code does not.
			// A value slot does not count: "{0} Points" is the word "Points".
			std::string bare;
			bool        inSlot = false;
			for (const char c : Trim(a_text)) {
				if (c == '{') {
					inSlot = true;
				} else if (c == '}') {
					inSlot = false;
				} else if (!inSlot) {
					bare += c;
				}
			}
			const std::string_view word = Trim(bare);
			bool                   plain = word.size() >= 4;
			for (std::size_t i = 0; plain && i < word.size(); ++i) {
				const char c = word[i];
				const bool lower = c >= 'a' && c <= 'z';
				const bool upper = c >= 'A' && c <= 'Z';
				if (!lower && !upper) {
					plain = false;
				} else if (upper && i > 0 && word[i - 1] >= 'a' && word[i - 1] <= 'z') {
					plain = false;  // camelCase
				}
			}
			// Names of the setting the model would turn into something else.
			static const std::unordered_set<std::string_view> names{
				"forsworn", "stormcloak", "stormcloaks", "thalmor", "dovahkiin", "draugr", "falmer", "dwemer",
				"dremora", "daedra", "aedra", "khajiit", "argonian", "breton", "redguard", "altmer", "bosmer",
				"dunmer", "orsimer", "thane", "jarl", "housecarl", "septim", "lich", "atronach", "skyrim",
				"sneak", "sneaking", "speechcraft", "nightingale", "greybeards", "blades", "companions", "dawnguard",
				"dragonborn", "hearthfire", "solstheim", "sovngarde", "nirnroot", "skooma", "riekling", "spriggan"
			};
			// Four capitals or fewer is an acronym ("SKSE", "FISS"); "FISHING" is a word.
			if (plain && word.size() <= 4 && std::ranges::none_of(word, [](char a_c) { return a_c >= 'a' && a_c <= 'z'; })) {
				plain = false;
			}
			if (!plain || names.contains(LowerAscii(word))) {
				return {};
			}
		}
		// A file name ("Creatures.xml") is not text.
		for (const auto ext : { ".xml"sv, ".json"sv, ".ini"sv, ".esp"sv, ".esm"sv, ".esl"sv, ".dll"sv, ".txt"sv, ".swf"sv }) {
			const std::string_view core = Trim(a_text);
			if (core.size() > ext.size() && LowerAscii(core.substr(core.size() - ext.size())) == ext) {
				return {};
			}
		}

		// Portuguese and Spanish share the alphabet with English, so the words
		// decide. Many translation packs write their language into the English
		// files: a human translation is not English and must never go through an
		// English model, whatever the target.
		// (Portuguese players: only the Portuguese words count, as in 1.0.)
		const bool portuguese = a_target == Lang::kPortugueseBR;
		const bool italian = a_target == Lang::kItalian;
		const bool french = a_target == Lang::kFrench;  // French players: their own words are the French list
		const int  latinHits = portuguese ? t.portugueseHits : french ? t.frenchHits : t.latinHits + (italian ? t.italianHits : 0);
		if (latinHits > 0 && t.englishHits < 4 * latinHits) {
			return {};
		}
		// A text with no English word of its own, shown among Portuguese or
		// Spanish ones ("Arqueiro" in a translated menu), is taken as theirs.
		const int contextLatin = portuguese ? a_context.portugueseHits : french ? a_context.frenchHits : a_context.latinHits + (italian ? a_context.italianHits : 0);
		if (!portuguese && t.englishHits == 0 && contextLatin > 0 && a_context.englishHits < 4 * contextLatin) {
			return {};
		}

		switch (a_target) {
		case Lang::kRussian:
			return "en-ru"sv;
		case Lang::kJapanese:
			return "en-ja"sv;
		case Lang::kChinese:
			return "en-zh"sv;
		case Lang::kKorean:
			return "en-ko"sv;
		default:
			break;
		}

		const auto model = a_target == Lang::kSpanish ? "en-es"sv : italian ? "en-it"sv : a_target == Lang::kGerman ? "en-de"sv : french ? "en-fr"sv : a_target == Lang::kPolish ? "en-pl"sv : "en-pt"sv;
		if (t.englishHits > 0) {
			return model;
		}
		// No evidence in the text itself: the company it keeps decides.
		const bool contextIsEnglish = a_context.englishHits >= 3 && a_context.latinExtended == 0 &&
		                              a_context.englishHits >= 4 * contextLatin;
		return contextIsEnglish ? model : std::string_view{};
	}

	namespace
	{
		constexpr Lang kAll[] = { Lang::kPortugueseBR, Lang::kRussian, Lang::kJapanese, Lang::kChinese,
			Lang::kEnglish, Lang::kSpanish, Lang::kKorean, Lang::kItalian, Lang::kGerman, Lang::kFrench, Lang::kPolish };

		std::string_view ModelCode(Lang a_lang)
		{
			switch (a_lang) {
			case Lang::kRussian:
				return "ru"sv;
			case Lang::kJapanese:
				return "ja"sv;
			case Lang::kChinese:
				return "zh"sv;
			case Lang::kEnglish:
				return "en"sv;
			case Lang::kSpanish:
				return "es"sv;
			case Lang::kKorean:
				return "ko"sv;
			case Lang::kItalian:
				return "it"sv;
			case Lang::kGerman:
				return "de"sv;
			case Lang::kFrench:
				return "fr"sv;
			case Lang::kPolish:
				return "pl"sv;
			default:
				return "pt"sv;
			}
		}

		// "ko-en" for English players, "ko-en+en-pt" for the others. Built once,
		// so the views stay valid.
		std::string_view Route(Lang a_source, Lang a_target)
		{
			static const auto routes = []() {
				std::unordered_map<int, std::string> out;
				for (const auto src : kAll) {
					for (const auto trg : kAll) {
						if (src == trg || src == Lang::kEnglish || src == Lang::kPolish) {
							continue;
						}
						std::string route = std::format("{}-en", ModelCode(src));
						if (trg != Lang::kEnglish) {
							route += std::format("+en-{}", ModelCode(trg));
						}
						out.emplace(static_cast<int>(src) * 16 + static_cast<int>(trg), std::move(route));
					}
				}
				return out;
			}();
			const auto it = routes.find(static_cast<int>(a_source) * 16 + static_cast<int>(a_target));
			return it == routes.end() ? std::string_view{} : std::string_view(it->second);
		}

		// Portuguese, Spanish or Italian, when the words say so clearly; English or
		// unclear gives nothing.
		std::optional<Lang> LatinLanguage(const Tally& a_t)
		{
			const int foreign = a_t.latinHits + a_t.italianHits + a_t.frenchHits;
			if (foreign == 0 || a_t.englishHits >= 4 * foreign) {
				return std::nullopt;
			}
			const int pt = a_t.ptOnly + a_t.ptMarks;
			const int es = a_t.esOnly + a_t.esMarks;
			const int it = a_t.itOnly + a_t.itMarks;
			const int fr = a_t.frenchHits + a_t.frMarks;
			// A clear win only: two signs more than the next language.
			const auto wins = [](int a_win, int a_other1, int a_other2, int a_other3) { return a_win >= std::max({ a_other1, a_other2, a_other3 }) + 2; };
			if (wins(pt, es, it, fr)) {
				return Lang::kPortugueseBR;
			}
			if (wins(es, pt, it, fr)) {
				return Lang::kSpanish;
			}
			if (wins(it, pt, es, fr)) {
				return Lang::kItalian;
			}
			if (wins(fr, pt, es, it)) {
				return Lang::kFrench;
			}
			return std::nullopt;
		}

		std::optional<Lang> SourceLanguage(std::string_view a_text, const Tally& t, const Tally& a_context, Lang a_target)
		{
			// Japanese never writes the simplified forms: "显示の伤害" is Chinese with a
			// stray の, left as it is.
			// For Chinese players one kana is not enough ("魔法の力" in a title).
			if (t.kanaOnly > 0 && t.cyrillic == 0 && t.hangul == 0) {
				if (t.zhMarks > 0 || (a_target == Lang::kChinese && t.kanaOnly < 2)) {
					return std::nullopt;
				}
				return Lang::kJapanese;
			}
			// Korean may carry a few Chinese characters (hanja) among the hangul.
			if (t.hangul >= 2 && t.cyrillic == 0 && t.kana == 0 && t.hangul > t.cjk) {
				return Lang::kKorean;
			}
			if (t.cyrillic >= 2 && t.cjk == 0 && t.hangul == 0 && t.kana == 0) {
				return Lang::kRussian;
			}
			if (t.cjk >= 2 && t.cyrillic == 0 && t.hangul == 0 && t.kanaOnly == 0) {
				// Kanji alone: the forms only one of the two languages writes decide,
				// then the page (kana around it is Japanese). Traditional Chinese is
				// left as it is: the Chinese model reads simplified only.
				if (t.tradMarks > 0) {
					return std::nullopt;
				}
				if (t.zhMarks != t.jaMarks) {
					return t.zhMarks > t.jaMarks ? Lang::kChinese : Lang::kJapanese;
				}
				// Japanese and Chinese players: kanji they can read may be their own
				// language; only the text itself may say otherwise.
				if (a_target == Lang::kJapanese || a_target == Lang::kChinese) {
					return std::nullopt;
				}
				if (a_context.zhMarks != a_context.jaMarks) {
					return a_context.zhMarks > a_context.jaMarks ? Lang::kChinese : Lang::kJapanese;
				}
				return a_context.kanaOnly > 0 ? Lang::kJapanese : Lang::kChinese;
			}
			// One Latin word alone is not judged (names, words the languages share);
			// the word list covers the labels.
			if (t.cyrillic > 0 || t.cjk > 0 || t.hangul > 0 || t.asciiLetters + t.latinExtended < 2 || t.words < 2) {
				return std::nullopt;
			}
			// A word only the player's language uses: the text is (partly) theirs already.
			if ((a_target == Lang::kPortugueseBR && t.ptOnly + t.ptMarks > 0) || (a_target == Lang::kSpanish && t.esOnly + t.esMarks > 0) ||
				(a_target == Lang::kItalian && t.itOnly + t.itMarks > 0) || (a_target == Lang::kFrench && t.frenchHits > 0)) {
				return std::nullopt;
			}
			// A file name ("Creatures.xml") is not text.
			const std::string_view core = Trim(a_text);
			for (const auto ext : { ".xml"sv, ".json"sv, ".ini"sv, ".esp"sv, ".esm"sv, ".esl"sv, ".dll"sv, ".txt"sv, ".swf"sv }) {
				if (core.size() > ext.size() && LowerAscii(core.substr(core.size() - ext.size())) == ext) {
					return std::nullopt;
				}
			}
			if (const auto own = LatinLanguage(t)) {
				return own;
			}
			// No word of any list ("Arqueiro forte"): the page decides, for a phrase only
			// (two words are often a name).
			// Not for English players: an English phrase with no listed word ("Iron Sword")
			// must stay English.
			if (a_target != Lang::kEnglish && t.englishHits == 0 && t.latinHits + t.italianHits == 0 && t.words >= 3) {
				return LatinLanguage(a_context);
			}
			return std::nullopt;
		}
	}

	std::string_view PickModel(std::string_view a_text, Lang a_target, const Tally& a_context)
	{
		// Polish text (any target) is left alone: there is no Polish source model, and a Polish target keeps its own text.
		if (polish::IsPolish(a_text)) {
			return {};
		}
		if (const auto model = PickFromEnglish(a_text, a_target, a_context); !model.empty()) {
			return model;
		}
		if (a_text.size() > 1500 || !ValidUtf8(a_text)) {
			return {};
		}
		const auto source = SourceLanguage(a_text, Count(a_text), a_context, a_target);
		if (!source || *source == a_target) {
			return {};  // the player's own language, or not sure
		}
		return Route(*source, a_target);
	}

	std::pair<std::string_view, std::string_view> SplitRoute(std::string_view a_route)
	{
		const auto plus = a_route.find('+');
		if (plus == std::string_view::npos) {
			return { a_route, {} };
		}
		return { a_route.substr(0, plus), a_route.substr(plus + 1) };
	}

	std::vector<Piece> Split(std::string_view a_text)
	{
		std::vector<Piece> pieces;
		std::string        current;
		const auto         flush = [&]() {
			if (current.empty()) {
				return;
			}
			const Tally t = Count(current);
			const bool  hasLetters = t.asciiLetters + t.latinExtended + t.cyrillic + t.kana + t.cjk + t.hangul > 0;
			pieces.push_back({ std::move(current), hasLetters });
			current.clear();
		};

		for (std::size_t i = 0; i < a_text.size(); ++i) {
			const char c = a_text[i];
			if (c == '<') {
				const auto end = a_text.find('>', i);
				if (end != std::string_view::npos && end - i <= 200) {
					flush();
					pieces.push_back({ std::string(a_text.substr(i, end - i + 1)), false });
					i = end;
					continue;
				}
			}
			if (c == '\n' || c == '\r') {
				flush();
				pieces.push_back({ std::string(1, c), false });
				continue;
			}
			// Translation files write a line break as the two characters \n.
			if (c == '\\' && i + 1 < a_text.size() && a_text[i + 1] == 'n') {
				flush();
				pieces.push_back({ "\\n", false });
				++i;
				continue;
			}
			current += c;
		}
		flush();
		return pieces;
	}

	bool TokensKept(std::string_view a_source, std::string_view a_output)
	{
		return Tokens(a_source) == Tokens(a_output);
	}

	namespace
	{
		using WordPair = std::pair<std::string_view, std::string_view>;

		// Whole words only, lower-case keys; the first letter's case is carried over.
		std::string ReplaceWords(const std::string& a_text, std::span<const WordPair> pairs)
		{
			const auto isWordByte = [](unsigned char a_c) {
				return a_c >= 0x80 || std::isalnum(a_c) != 0 || a_c == '-';
			};

			std::string out;
			out.reserve(a_text.size() + 16);
			std::size_t i = 0;
			while (i < a_text.size()) {
				if (!isWordByte(static_cast<unsigned char>(a_text[i]))) {
					out += a_text[i++];
					continue;
				}
				std::size_t j = i;
				while (j < a_text.size() && isWordByte(static_cast<unsigned char>(a_text[j]))) {
					++j;
				}
				const std::string_view word(a_text.data() + i, j - i);
				// Lower-case copy for the lookup: only the ASCII first letter varies in practice.
				std::string lower(word);
				const bool  capital = !lower.empty() && lower[0] >= 'A' && lower[0] <= 'Z';
				for (auto& ch : lower) {
					if (ch >= 'A' && ch <= 'Z') {
						ch = static_cast<char>(ch | 0x20);
					}
				}
				std::string_view replacement = word;
				for (const auto& [from, to] : pairs) {
					if (lower == from) {
						replacement = to;
						break;
					}
				}
				if (replacement.data() == word.data()) {
					out += word;
				} else {
					std::string fixed(replacement);
					if (capital && !fixed.empty() && fixed[0] >= 'a' && fixed[0] <= 'z') {
						fixed[0] = static_cast<char>(fixed[0] & ~0x20);
					}
					out += fixed;
				}
				i = j;
			}
			return out;
		}

		void ReplaceAll(std::string& a_text, std::string_view a_from, std::string_view a_to)
		{
			for (auto at = a_text.find(a_from); at != std::string::npos; at = a_text.find(a_from, at + a_to.size())) {
				a_text.replace(at, a_from.size(), a_to);
			}
		}
	}

	std::string ToBrazilian(std::string a_text)
	{
		static constexpr WordPair pairs[] = {
			{ "ecrã", "tela" },
			{ "ecrãs", "telas" },
			{ "ficheiro", "arquivo" },
			{ "ficheiros", "arquivos" },
			{ "utilizador", "usuário" },
			{ "utilizadores", "usuários" },
			{ "definições", "configurações" },
			{ "definição", "configuração" },
			{ "premir", "pressionar" },
			{ "premido", "pressionado" },
			{ "desactivar", "desativar" },
			{ "activar", "ativar" },
			{ "activado", "ativado" },
			{ "desactivado", "desativado" },
			{ "acção", "ação" },
			{ "acções", "ações" },
			{ "actual", "atual" },
			{ "actualizar", "atualizar" },
			{ "actualização", "atualização" },
			{ "selecção", "seleção" },
			{ "seleccionar", "selecionar" },
			{ "seleccionado", "selecionado" },
			{ "direcção", "direção" },
			{ "objecto", "objeto" },
			{ "objectos", "objetos" },
			{ "efectuar", "efetuar" },
			{ "registo", "registro" },
			{ "registar", "registrar" },
			{ "secção", "seção" },
			{ "secções", "seções" },
			{ "castanho", "marrom" },
			{ "registos", "registros" },
			{ "equipa", "equipe" },
			{ "controlo", "controle" },
			{ "controlos", "controles" },
			{ "planeado", "planejado" },
			{ "palavra-passe", "senha" },
			{ "contacto", "contato" },
			{ "facto", "fato" },
			{ "óptimo", "ótimo" },
			{ "optimizar", "otimizar" },
			{ "optimização", "otimização" },
		};
		return ReplaceWords(a_text, pairs);
	}

	std::string GameTermsPt(std::string_view a_source, std::string a_text)
	{
		// The model does not know the game: it writes the everyday word. Where the
		// English names the stat, the word the game itself uses goes in.
		const auto source = LowerAscii(a_source);
		if (source.find("health") != std::string::npos) {
			static constexpr WordPair pairs[] = { { "saúde", "vida" } };
			a_text = ReplaceWords(a_text, pairs);
		}
		if (source.find("vanilla") != std::string::npos) {
			// "vanilla" (the unmodded game) comes back as the flavour. "armas de
			// baunilha" -> "armas originais", "jogo de baunilha" -> "jogo original".
			for (const std::string_view word : { "baunilha"sv, "Baunilha"sv, "BAUNILHA"sv }) {
				for (auto at = a_text.find(word); at != std::string::npos; at = a_text.find(word, at)) {
					auto       start = at;
					const bool upper = word[1] == 'A';
					for (const std::string_view link : { " de "sv, " da "sv, " DE "sv, " DA "sv }) {
						if (start >= link.size() && std::string_view(a_text).substr(start - link.size(), link.size()) == link) {
							start -= link.size() - 1;  // keep the space before it
							break;
						}
					}
					// Plural when the word before it is.
					bool plural = false;
					if (start >= 2 && a_text[start - 1] == ' ') {
						const char last = a_text[start - 2];
						plural = last == 's' || last == 'S';
					}
					std::string_view to = upper ? (plural ? "ORIGINAIS"sv : "ORIGINAL"sv) : (plural ? "originais"sv : "original"sv);
					std::string      fixed(to);
					if (!upper && word[0] == 'B' && start == at) {
						fixed[0] = 'O';
					}
					a_text.replace(start, at + word.size() - start, fixed);
					at = start + fixed.size();
				}
			}
		}
		if (source.find("stamina") != std::string::npos && source.find("resist") == std::string::npos) {
			static constexpr WordPair pairs[] = { { "resistência", "vigor" } };
			auto replaced = ReplaceWords(a_text, pairs);
			if (replaced != a_text) {
				// "resistência" is feminine, "vigor" is not.
				for (const auto& [from, to] : { WordPair{ "da vigor", "do vigor" }, { "Da vigor", "Do vigor" }, { "na vigor", "no vigor" },
						 { "Na vigor", "No vigor" }, { " a vigor", " o vigor" }, { "A vigor", "O vigor" }, { "à vigor", "ao vigor" },
						 { "sua vigor", "seu vigor" }, { "Sua vigor", "Seu vigor" }, { "pela vigor", "pelo vigor" }, { "uma vigor", "um vigor" } }) {
					ReplaceAll(replaced, from, to);
				}
				a_text = std::move(replaced);
			}
		}
		return a_text;
	}

	std::string StripModelNoise(std::string_view a_source, std::string a_text, Lang a_target)
	{
		// A label the model cannot read comes back with "translation" or
		// "in English" stuck to it.
		std::span<const std::string_view> tails;
		static constexpr std::string_view pt[] = { "(Tradução)", "Tradução", "(em inglês)", "(Em inglês)", "Em inglês", "em inglês" };
		static constexpr std::string_view ru[] = { "(перевод)", "Перевод", "(на английском)", "(англ.)" };
		static constexpr std::string_view ja[] = { "(翻訳)", "翻訳", "(英語)", "（英語）" };
		static constexpr std::string_view zh[] = { "(翻译)", "翻译", "(英文)", "（英文）", "(英语)", "（英语）" };
		static constexpr std::string_view es[] = { "(Traducción)", "Traducción", "(en inglés)", "(En inglés)", "En inglés", "en inglés" };
		static constexpr std::string_view ko[] = { "(번역)", "번역", "(영어)", "（영어）" };
		static constexpr std::string_view it[] = { "(Traduzione)", "Traduzione", "(in inglese)", "(In inglese)", "In inglese", "in inglese" };
		static constexpr std::string_view fr[] = { "(Traduction)", "Traduction", "(en anglais)", "(En anglais)", "En anglais", "en anglais" };
		static constexpr std::string_view de[] = { "(Übersetzung)", "Übersetzung", "(auf Englisch)", "(Auf Englisch)", "Auf Englisch", "auf Englisch" };
		static constexpr std::string_view pl[] = { "(Tłumaczenie)", "Tłumaczenie", "(po angielsku)", "(Po angielsku)", "Po angielsku", "po angielsku" };
		switch (a_target) {
		case Lang::kPolish:
			tails = pl;
			break;
		case Lang::kSpanish:
			tails = es;
			break;
		case Lang::kKorean:
			tails = ko;
			break;
		case Lang::kItalian:
			tails = it;
			break;
		case Lang::kGerman:
			tails = de;
			break;
		case Lang::kFrench:
			tails = fr;
			break;
		case Lang::kPortugueseBR:
			tails = pt;
			break;
		case Lang::kRussian:
			tails = ru;
			break;
		case Lang::kJapanese:
			tails = ja;
			break;
		case Lang::kChinese:
			tails = zh;
			break;
		default:
			return a_text;
		}
		const auto source = LowerAscii(a_source);
		if (source.find("transl") != std::string::npos || source.find("english") != std::string::npos) {
			return a_text;
		}
		for (const auto tail : tails) {
			const std::string_view core = Trim(a_text);
			if (core.size() > tail.size() && core.ends_with(tail)) {
				a_text = std::string(Trim(core.substr(0, core.size() - tail.size())));
				break;
			}
		}
		return a_text;
	}

	std::string PolishSafeEnglish(std::string_view a_english)
	{
		static const std::pair<std::string_view, std::string_view> swaps[] = {
			{ "disabled", "turned off" }, { "disable", "turn off" }, { "enabled", "turned on" }, { "enable", "turn on" },
			{ "followers", "companions" }, { "follower", "companion" },
		};
		const auto has = [](char a_ch, std::string_view a_set) { return a_ch != '\0' && a_set.find(a_ch) != std::string_view::npos; };
		std::string out;
		out.reserve(a_english.size());
		int         braces = 0;  // {tokens} and $-keys are never touched (1.6.1)
		std::size_t i = 0;
		while (i < a_english.size()) {
			const auto c = static_cast<unsigned char>(a_english[i]);
			if (c == '{') {
				++braces;
			} else if (c == '}' && braces > 0) {
				--braces;
			}
			if (braces > 0 || !std::isalpha(c)) {
				out += static_cast<char>(c);
				++i;
				continue;
			}
			std::size_t end = i;
			while (end < a_english.size() && std::isalpha(static_cast<unsigned char>(a_english[end]))) {
				++end;
			}
			const std::string word(a_english.substr(i, end - i));
			const std::string lower = LowerAscii(word);
			const char        before = i == 0 ? '\0' : a_english[i - 1];
			const char        after = end < a_english.size() ? a_english[end] : '\0';
			const char        afterNext = end + 1 < a_english.size() ? a_english[end + 1] : '\0';
			// Part of a token ("$Enabled", "enabled_mods.txt", "Requires Follower.esp") or a name
			// ("Nether's Follower Framework"): left as it is.
			bool keep = has(before, "$%_.\\") || std::isalnum(static_cast<unsigned char>(before)) || has(after, "_") ||
			            std::isalnum(static_cast<unsigned char>(after)) || (after == '.' && std::isalpha(static_cast<unsigned char>(afterNext)));
			bool swapped = false;
			for (const auto& [from, to] : swaps) {
				if (!keep && lower == from) {
					if (after == ' ' && std::isupper(static_cast<unsigned char>(afterNext)) && from.starts_with("follower")) {
						keep = true;
						break;
					}
					std::string repl(to);
					if (word.size() > 1 && std::ranges::all_of(word, [](char ch) { return std::isupper(static_cast<unsigned char>(ch)); })) {
						for (auto& ch : repl) {
							ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
						}
					} else if (std::isupper(static_cast<unsigned char>(word[0]))) {
						repl[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(repl[0])));
					}
					out += repl;
					swapped = true;
					break;
				}
			}
			if (!swapped) {
				out += word;
			}
			i = end;
		}
		return out;
	}

	std::string Narrow(std::wstring_view a_wide)
	{
		std::string out;
		out.reserve(a_wide.size() * 2);
		for (std::size_t i = 0; i < a_wide.size(); ++i) {
			char32_t cp = a_wide[i];
			if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < a_wide.size()) {
				const char32_t low = a_wide[i + 1];
				if (low >= 0xDC00 && low <= 0xDFFF) {
					cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
					++i;
				}
			}
			Append(out, cp);
		}
		return out;
	}

	std::wstring Widen(std::string_view a_utf8)
	{
		std::wstring out;
		out.reserve(a_utf8.size());
		std::size_t pos = 0;
		while (pos < a_utf8.size()) {
			const char32_t cp = Next(a_utf8, pos);
			if (cp >= 0x10000) {
				const char32_t v = cp - 0x10000;
				out += static_cast<wchar_t>(0xD800 + (v >> 10));
				out += static_cast<wchar_t>(0xDC00 + (v & 0x3FF));
			} else {
				out += static_cast<wchar_t>(cp);
			}
		}
		return out;
	}

	std::string_view Trim(std::string_view a_text)
	{
		const auto isSpace = [](char a_c) { return a_c == ' ' || a_c == '\t' || a_c == '\n' || a_c == '\r'; };
		while (!a_text.empty() && isSpace(a_text.front())) {
			a_text.remove_prefix(1);
		}
		while (!a_text.empty() && isSpace(a_text.back())) {
			a_text.remove_suffix(1);
		}
		return a_text;
	}

	Peeled PeelTags(std::string_view a_text)
	{
		std::size_t head = 0;
		// The end of a tag the script opened in another piece: "<font color='" + c + "'>Text</font>".
		if (a_text.starts_with("'>") || a_text.starts_with("\">")) {
			head = 2;
		}
		while (head < a_text.size() && a_text[head] == '<') {
			const auto close = a_text.find('>', head);
			if (close == std::string_view::npos) {
				break;
			}
			head = close + 1;
		}
		std::size_t tail = a_text.size();
		while (tail > head && a_text[tail - 1] == '>') {
			const auto open = a_text.rfind('<', tail - 1);
			if (open == std::string_view::npos || open < head) {
				break;
			}
			tail = open;
		}
		return { a_text.substr(0, head), a_text.substr(head, tail - head), a_text.substr(tail) };
	}
}
