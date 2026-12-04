#include "autolink.h"

#include <QByteArray>
#include <QChar>
#include <QUrl>

#include <algorithm>
#include <cstring>

namespace autolink {

namespace {

#include "autolinktlds.inc"

constexpr int kTldCount = static_cast<int>(sizeof(kTlds) / sizeof(kTlds[0]));

// Bare addresses never end with these (file names: readme.md, script.py, libfoo.so, archive.zip, clip.mov, ...).
const char* const kFileTldList[] = {"java", "md", "mov", "ps", "py", "sc", "sh", "so", "zip"};

struct Cp {
    uint ucs = 0;
    int  len = 1;
};

// The code point at i (text[0, n) only).
Cp cpAt(const QString& text, int i, int n)
{
    const QChar c = text.at(i);
    if (c.isHighSurrogate() && i + 1 < n && text.at(i + 1).isLowSurrogate())
        return {QChar::surrogateToUcs4(c, text.at(i + 1)), 2};
    return {c.unicode(), 1};
}

// The code point that ends right before i (i > 0).
Cp cpBefore(const QString& text, int i)
{
    const QChar c = text.at(i - 1);
    if (c.isLowSurrogate() && i >= 2 && text.at(i - 2).isHighSurrogate())
        return {QChar::surrogateToUcs4(text.at(i - 2), c), 2};
    return {c.unicode(), 1};
}

bool isAsciiLetter(uint c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool isAsciiDigit(uint c)
{
    return c >= '0' && c <= '9';
}

// Format and control marks that end a word (soft hyphen, bidi marks, zero widths, line and paragraph separators,
// embeddings and isolates, word joiner and invisible operators, interlinear annotations, U+FFFC).
bool isBoundaryControl(uint c)
{
    return c == 0x00AD || c == 0x061C || c == 0x180E || c == 0xFEFF || (c >= 0x200B && c <= 0x200F) || (c >= 0x2028 && c <= 0x202E)
           || (c >= 0x2060 && c <= 0x2064) || (c >= 0x2066 && c <= 0x2069) || (c >= 0xFFF9 && c <= 0xFFFC);
}

// Invisible characters that join or split a word without ending it: soft hyphen, zero width space, non-joiner and joiner,
// word joiner, zero width no-break space. Right after a letter or digit they are inside a word ("exam\u00ADple.com").
bool isInvisibleJoiner(uint c)
{
    return c == 0x00AD || (c >= 0x200B && c <= 0x200D) || c == 0x2060 || c == 0xFEFF;
}

// Variation selectors and the combining marks for symbols (an emoji's U+FE0F, a keycap's U+20E3): part of an emoji,
// never of a name.
bool isEmojiMark(uint c)
{
    return (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x20D0 && c <= 0x20FF) || (c >= 0xE0100 && c <= 0xE01EF);
}

// The parts of text[0, n) that an explicit embedding, override or isolate holds (it can show their text in another
// order), each from its first control to the one that closes it; one never closed holds the rest. As the bidi algorithm
// pairs them (UAX #9): a PDF closes the last embedding or override opened inside the current isolate, a PDI the last
// isolate and everything opened inside it, and one that matches nothing closes nothing.
struct Held {
    int from = 0;
    int to   = 0;
};
QVector<Held> heldParts(const QString& text, int n)
{
    QVector<Held> out;
    QVector<bool> open; // true: an isolate
    int           isolates = 0;
    int           from     = -1;
    for (int k = 0; k < n; ++k) {
        const ushort c = text.at(k).unicode();
        if (c < 0x202A || (c > 0x202E && c < 0x2066) || c > 0x2069)
            continue;
        if (c == 0x202C) { // PDF
            if (!open.isEmpty() && !open.last())
                open.removeLast();
        } else if (c == 0x2069) { // PDI
            if (isolates > 0) {
                while (!open.last())
                    open.removeLast();
                open.removeLast();
                --isolates;
            }
        } else {
            if (open.isEmpty())
                from = k;
            open.append(c >= 0x2066);
            isolates += c >= 0x2066 ? 1 : 0;
        }
        if (open.isEmpty() && from >= 0) {
            out.append({from, k + 1});
            from = -1;
        }
    }
    if (from >= 0)
        out.append({from, n});
    return out;
}

bool isSpace(uint c)
{
    return QChar::isSpace(c) || c == 0x00A0 || c == 0x2028 || c == 0x2029 || c == 0x3000 || c == 0x202F || c == 0x2007;
}

bool isLabelChar(uint c)
{
    if (c < 0x80)
        return isAsciiLetter(c) || isAsciiDigit(c) || c == '-';
    if (isBoundaryControl(c) || isEmojiMark(c))
        return false;
    return QChar::isLetter(c) || QChar::isMark(c) || QChar::category(c) == QChar::Number_DecimalDigit;
}

// A name starts with a letter or a digit (never '-', never a mark).
bool isLabelStart(uint c)
{
    if (c < 0x80)
        return isAsciiLetter(c) || isAsciiDigit(c);
    return QChar::isLetter(c) || QChar::category(c) == QChar::Number_DecimalDigit;
}

bool isWordChar(uint c)
{
    return QChar::isLetter(c) || QChar::isNumber(c) || QChar::isMark(c);
}

bool inAscii(uint c, const char* set)
{
    return c < 0x80 && c != 0 && std::strchr(set, static_cast<char>(c)) != nullptr;
}

// Never starts right after one of these (part of a path, an e-mail, a scheme, a longer name, a hash tag).
bool startRejects(uint c)
{
    return inAscii(c, "-_.@/\\:%&=+~#$^|");
}

// Right after the host: not an address (foo.com_bak, a.com@b, ...).
bool endRejects(uint c)
{
    return inAscii(c, "_@%&=+~$\\|^");
}

bool isTailChar(uint c)
{
    if (c < 0x80)
        return c >= 0x21 && c <= 0x7E && !inAscii(c, "<>\"`{}|\\^");
    return QChar::isLetter(c) || QChar::isMark(c) || QChar::isNumber(c);
}

bool isArabicLetter(uint c)
{
    return c >= 0x80 && QChar::isLetter(c) && QChar::script(c) == QChar::Script_Arabic;
}

// A ZWNJ at k inside a Persian or Arabic word of a path (between two of its letters): part of the word (the Persian for
// "sign-up" is written with one).
bool zwnjInWord(const QString& text, int k, int n)
{
    return k > 0 && k + 1 < n && isArabicLetter(cpBefore(text, k).ucs) && isArabicLetter(cpAt(text, k + 1, n).ucs);
}

// Right after a '[' at k - 1: a closing tag ("[/img]", "[/url]", "[/spoiler]") or a text spoiler's opening marker, which
// TeamSpeak shows as text. A path ends before that '['.
bool tagAt(const QString& text, int k, int n)
{
    if (k < n && text.at(k) == QLatin1Char('/'))
        return true;
    return k + 8 <= n && text.midRef(k, 8).compare(QLatin1String("spoiler]"), Qt::CaseInsensitive) == 0;
}

bool startOk(const QString& text, int i)
{
    if (i == 0)
        return true;
    Cp  p  = cpBefore(text, i);
    int at = i - p.len; // where p starts
    if (p.ucs == 0x20E3)
        return true; // a keycap emoji ("1\uFE0F\u20E3") ends right before
    while (isEmojiMark(p.ucs) && at > 0) { // an emoji's variation selector: its base decides
        p = cpBefore(text, at);
        at -= p.len;
    }
    if (isEmojiMark(p.ucs))
        return true;
    if (startRejects(p.ucs))
        return false;
    if (isInvisibleJoiner(p.ucs)) // ends a word only when no letter or digit is right before it
        return at == 0 || !isWordChar(cpBefore(text, at).ucs);
    if (isBoundaryControl(p.ucs) || isSpace(p.ucs))
        return true;
    return !isWordChar(p.ucs);
}

struct Label {
    int from = 0;
    int to   = 0;
};

// 1-63 characters, no '-' at either end, its letters all of one script (letters of no script of their own, such as the
// mathematical ones, count as one more script). *script: that script (Script_Unknown: no letter).
bool labelOk(const QString& text, const Label& l, int n, QChar::Script* script)
{
    *script          = QChar::Script_Unknown;
    const int length = l.to - l.from;
    if (length < 1 || length > 63 || text.at(l.from) == QLatin1Char('-') || text.at(l.to - 1) == QLatin1Char('-'))
        return false;
    bool first = true;
    for (int k = l.from; k < l.to;) {
        const Cp cp = cpAt(text, k, n);
        k += cp.len;
        if (cp.ucs < 0x80 ? !isAsciiLetter(cp.ucs) : !QChar::isLetter(cp.ucs))
            continue;
        const QChar::Script s = cp.ucs < 0x80 ? QChar::Script_Latin : QChar::script(cp.ucs);
        if (s == QChar::Script_Inherited)
            continue;
        if (first) {
            *script = s;
            first   = false;
        } else if (s != *script) {
            return false; // a Latin word glued to Persian, a Cyrillic letter in a Latin name, a mathematical letter
        }
    }
    return true;
}

// The labels before labels[last] (the top-level domain): each one fine, at least one letter, all their letters of one
// script (a Persian word glued to an address by a full stop is no part of its host).
bool namesOk(const QString& text, const QVector<Label>& labels, int last, int n)
{
    QChar::Script script = QChar::Script_Unknown;
    for (int l = 0; l < last; ++l) {
        QChar::Script s = QChar::Script_Unknown;
        if (!labelOk(text, labels.at(l), n, &s))
            return false;
        if (s == QChar::Script_Unknown)
            continue;
        if (script != QChar::Script_Unknown && s != script)
            return false;
        script = s;
    }
    return script != QChar::Script_Unknown;
}

// ASCII letters only, 2-24 of them, a known top-level domain.
bool tldOk(const QString& text, const Label& l)
{
    const int length = l.to - l.from;
    if (length < 2 || length > 24)
        return false;
    for (int k = l.from; k < l.to; ++k) {
        if (!isAsciiLetter(text.at(k).unicode()))
            return false;
    }
    return isTld(QStringView(text).mid(l.from, length));
}

bool lowerIn(const QString& text, const Label& l, const char* const* list, int count)
{
    char key[32];
    const int length = l.to - l.from;
    if (length <= 0 || length >= static_cast<int>(sizeof(key)))
        return false;
    for (int k = 0; k < length; ++k)
        key[k] = static_cast<char>(QChar::toLower(text.at(l.from + k).unicode()));
    key[length] = 0;
    for (int k = 0; k < count; ++k) {
        if (std::strcmp(list[k], key) == 0)
            return true;
    }
    return false;
}

// "How", "Com": a capital first letter and a small letter after it (all capitals read like an address).
bool capitalized(const QString& text, const Label& l)
{
    if (!text.at(l.from).isUpper())
        return false;
    for (int k = l.from + 1; k < l.to; ++k) {
        if (text.at(k).isLower())
            return true;
    }
    return false;
}

// TeamSpeak's own ports (voice, ServerQuery, WebQuery, file transfer, TSDNS) and the first labels that name a TeamSpeak
// server: a TeamSpeak server's address ("ts.example.com:9987"), no web page.
bool isTeamSpeakPort(int port)
{
    return port == 9987 || port == 10011 || port == 10022 || port == 10080 || port == 10443 || port == 30033 || port == 41144;
}
const char* const kTeamSpeakHostList[] = {"teamspeak", "ts", "ts3", "ts5"};

bool allEligible(const QBitArray* eligible, int from, int to)
{
    if (!eligible)
        return true;
    if (from < 0 || to > eligible->size())
        return false;
    for (int k = from; k < to; ++k) {
        if (!eligible->testBit(k))
            return false;
    }
    return true;
}

// The host in ACE form, lower case; empty: not a valid host name.
QByteArray aceOf(const QString& host)
{
    QByteArray ace = QUrl::toAce(host).toLower();
    if (ace.isEmpty() || ace.size() > 253)
        return {};
    int label = 0;
    for (const char c : qAsConst(ace)) {
        if (c == '.') {
            if (label == 0)
                return {};
            label = 0;
            continue;
        }
        if (++label > 63)
            return {};
    }
    return label == 0 ? QByteArray() : ace;
}

} // namespace

bool isTld(QStringView name)
{
    char key[32];
    const int length = static_cast<int>(name.size());
    if (length < 2 || length >= static_cast<int>(sizeof(key)))
        return false;
    for (int k = 0; k < length; ++k) {
        const ushort c = name.at(k).unicode();
        if (!isAsciiLetter(c))
            return false;
        key[k] = static_cast<char>(c | 0x20);
    }
    key[length] = 0;
    const char* const* end = kTlds + kTldCount;
    const char* const* it  = std::lower_bound(kTlds, end, key, [](const char* a, const char* b) { return std::strcmp(a, b) < 0; });
    return it != end && std::strcmp(*it, key) == 0;
}

int tldCount()
{
    return kTldCount;
}

const char* fileTlds()
{
    return "java md mov ps py sc sh so zip";
}

bool mayHold(const QString& text)
{
    const int n = qMin(static_cast<int>(text.size()), kMaxText);
    for (int i = text.indexOf(QLatin1Char('.'), 1); i > 0 && i + 1 < n; i = text.indexOf(QLatin1Char('.'), i + 1)) {
        if (isAsciiLetter(text.at(i + 1).unicode()) && isLabelChar(cpBefore(text, i).ucs))
            return true;
    }
    return false;
}

QVector<Match> find(const QString& text, const QBitArray* eligible)
{
    QVector<Match> out;
    int            n = qMin(static_cast<int>(text.size()), kMaxText);
    if (n < static_cast<int>(text.size()) && n > 0 && text.at(n - 1).isHighSurrogate())
        --n; // never half a character
    // Never what an explicit embedding, override or isolate holds (it can show text in another order: "moc.live" as
    // "evil.com"). A match never holds one of these controls, so one that starts outside lies wholly outside.
    const QVector<Held> held = heldParts(text, n);
    int                 h    = 0;
    QVector<Label>      labels;
    // Every candidate reads its host and its path once. After a rejected one the next starts after all it read (its host,
    // its port, its path); after a match, at its end (what its path dropped there, punctuation and closing brackets,
    // holds no start): so no character is read by more than a few candidates.
    int i = 0;
    while (i < n && out.size() < kMaxMatches) {
        while (h < held.size() && held.at(h).to <= i)
            ++h;
        if (h < held.size() && i >= held.at(h).from) {
            i = held.at(h).to;
            continue;
        }
        const Cp first = cpAt(text, i, n);
        if (!isLabelStart(first.ucs) || !startOk(text, i)) {
            i += first.len;
            continue;
        }
        // The host: labels joined by single dots.
        labels.clear();
        int j = i;
        for (;;) {
            int k = j;
            while (k < n) {
                const Cp cp = cpAt(text, k, n);
                if (!isLabelChar(cp.ucs))
                    break;
                k += cp.len;
            }
            if (k == j)
                break;
            labels.append({j, k});
            if (k + 1 < n && text.at(k) == QLatin1Char('.') && isLabelChar(cpAt(text, k + 1, n).ucs)) {
                j = k + 1;
                continue;
            }
            break;
        }
        const int count  = labels.size();
        int       resume = qMax(count > 0 ? labels.last().to : i, i + first.len); // never a start inside a rejected host
        if (count < 2) {
            i = resume;
            continue;
        }
        // The last label is the top-level domain. When it is none, the host may end at the label before it when that one
        // is (a missing space after the address's full stop: "example.com.Thanks").
        int last = count - 1;
        if (!tldOk(text, labels.at(last))) {
            if (count < 3 || !tldOk(text, labels.at(last - 1))) {
                i = resume;
                continue;
            }
            --last;
        }
        if (!namesOk(text, labels, last, n)) {
            i = resume;
            continue;
        }
        int hostEnd = labels.at(last).to;
        int pos     = hostEnd;
        if (pos < n && endRejects(text.at(pos).unicode())) {
            i = resume;
            continue;
        }
        bool tail = false; // a port, path, query or fragment
        if (pos < n && text.at(pos) == QLatin1Char(':')) {
            int k = pos + 1;
            while (k < n && k - pos <= 5 && isAsciiDigit(text.at(k).unicode()))
                ++k;
            const int  digits = k - pos - 1;
            const int  port   = digits > 0 ? text.midRef(pos + 1, digits).toInt() : 0;
            const uint after  = k < n ? cpAt(text, k, n).ucs : 0;
            const bool ends   = k >= n || inAscii(after, "/?#") || !(isLabelChar(after) || endRejects(after) || after == ':');
            if (digits > 0 && port >= 1 && port <= 65535 && ends) {
                if (isTeamSpeakPort(port)
                    || lowerIn(text, labels.first(), kTeamSpeakHostList, static_cast<int>(sizeof(kTeamSpeakHostList) / sizeof(kTeamSpeakHostList[0])))) {
                    i = qMax(resume, k); // a TeamSpeak server's address
                    continue;
                }
                pos  = k;
                tail = true;
            }
        }
        if (pos < n && inAscii(text.at(pos).unicode(), "/?#")) {
            // What a path may hold, its brackets counted on the way (so trimming them below reads nothing again).
            int k         = pos;
            int opened[2] = {0, 0}; // '(' and '['
            int closed[2] = {0, 0}; // ')' and ']'
            while (k < n) {
                const Cp cp = cpAt(text, k, n);
                if (cp.ucs == '[' && tagAt(text, k + 1, n))
                    break;
                if (!isTailChar(cp.ucs) && !(cp.ucs == 0x200C && zwnjInWord(text, k, n)))
                    break;
                opened[0] += cp.ucs == '(' ? 1 : 0;
                opened[1] += cp.ucs == '[' ? 1 : 0;
                closed[0] += cp.ucs == ')' ? 1 : 0;
                closed[1] += cp.ucs == ']' ? 1 : 0;
                k += cp.len;
            }
            resume              = qMax(resume, k);
            const int tailStart = pos;
            while (k > tailStart) {
                const ushort c = text.at(k - 1).unicode();
                if (inAscii(c, ".,;:!?'*")) {
                    --k;
                    continue;
                }
                const int kind = c == ')' ? 0 : (c == ']' ? 1 : -1);
                if (kind >= 0 && opened[kind] < closed[kind]) { // a closing bracket without its opening one inside
                    --closed[kind];
                    --k;
                    continue;
                }
                break;
            }
            if (k > tailStart && !(k == tailStart + 1 && inAscii(text.at(tailStart).unicode(), "?#"))) {
                pos  = k;
                tail = true;
            }
        }
        if (text.midRef(hostEnd, pos - hostEnd).contains(QLatin1String("#tsm"), Qt::CaseInsensitive)) {
            i = resume; // TS Media's own fragments (poll markers, update hints)
            continue;
        }
        const bool www = last >= 2 && text.midRef(labels.first().from, labels.first().to - labels.first().from).compare(QLatin1String("www"), Qt::CaseInsensitive) == 0;
        if (!www && !tail) {
            if (lowerIn(text, labels.at(last), kFileTldList, static_cast<int>(sizeof(kFileTldList) / sizeof(kFileTldList[0])))) {
                i = resume;
                continue;
            }
            if (capitalized(text, labels.at(last))) {
                // "example.com.It works": the host ends at the label before when that one is a top-level domain.
                if (last != count - 1 || count < 3 || !tldOk(text, labels.at(last - 1)) || capitalized(text, labels.at(last - 1))
                    || lowerIn(text, labels.at(last - 1), kFileTldList, static_cast<int>(sizeof(kFileTldList) / sizeof(kFileTldList[0])))
                    || !namesOk(text, labels, last - 1, n)) {
                    i = resume;
                    continue;
                }
                --last;
                hostEnd = labels.at(last).to;
                pos     = hostEnd;
            }
        }
        if (!allEligible(eligible, i, pos)) {
            i = resume;
            continue;
        }
        const QByteArray ace = aceOf(text.mid(i, hostEnd - i));
        if (ace.isEmpty()) {
            i = resume;
            continue;
        }
        Match m;
        m.start = i;
        m.end   = pos;
        m.href  = QString::fromLatin1("https://") + QString::fromLatin1(ace) + text.mid(hostEnd, pos - hostEnd);
        // Never longer than 2,048 characters; never "ts3file" (what TS Media's readers look for in a media link's href).
        if (m.href.size() > kMaxHref || m.href.contains(QLatin1String("ts3file"), Qt::CaseInsensitive)) {
            i = resume;
            continue;
        }
        out.append(m);
        i = pos;
    }
    return out;
}

} // namespace autolink
