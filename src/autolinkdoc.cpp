#include "autolinkdoc.h"

#include <QBitArray>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFragment>

#include <algorithm>

#include "autolink.h"
#include "darkchat.h"
#include "emojiformat.h"
#include "layoutdoc.h"
#include "polldoc.h"
#include "replydoc.h"
#include "textspoiler.h"
#include "textspoilerdoc.h"

namespace autolinkdoc {

namespace {

constexpr int kModuleFirst = QTextFormat::UserProperty + 0x7450; // TS Media's modules' properties
constexpr int kModuleLast  = QTextFormat::UserProperty + 0x74ff;

bool isFileLink(const QTextCharFormat& format)
{
    return format.isAnchor() && format.anchorHref().contains(QLatin1String("ts3file"), Qt::CaseInsensitive);
}

// TeamSpeak's plain text: no anchor, no picture or object, no HD emoji, no property of a TS Media module except a
// revealed text spoiler's own (its text is TeamSpeak's with a tint).
bool isPlainText(const QTextCharFormat& format)
{
    if (format.isAnchor() || !format.anchorHref().isEmpty() || format.isImageFormat() || format.objectType() != QTextFormat::NoObject
        || emojiformat::isHd(format))
        return false;
    const bool                revealed   = textspoilerdoc::kindOf(format) == textspoilerdoc::Revealed;
    const QMap<int, QVariant> properties = format.properties();
    for (auto it = properties.constBegin(); it != properties.constEnd(); ++it) {
        const int id = it.key();
        if (id < kModuleFirst || id > kModuleLast)
            continue;
        if (revealed && (id == textspoilerdoc::kKind || id == textspoilerdoc::kId || id == textspoilerdoc::kBefore))
            continue;
        return false;
    }
    return true;
}

// Properties a link may change without moving any text.
bool isMetric(int id)
{
    switch (id) {
    case QTextFormat::ForegroundBrush:
    case QTextFormat::BackgroundBrush:
    case QTextFormat::TextUnderlineColor:
    case QTextFormat::TextUnderlineStyle:
    case QTextFormat::FontUnderline:
    case QTextFormat::FontOverline:
    case QTextFormat::FontStrikeOut:
    case QTextFormat::IsAnchor:
    case QTextFormat::AnchorHref:
    case QTextFormat::AnchorName:
    case QTextFormat::TextToolTip:
        return false;
    default:
        return true;
    }
}

void exclude(QBitArray& eligible, int from, int to)
{
    for (int k = qMax(0, from); k < qMin(to, eligible.size()); ++k)
        eligible.clearBit(k);
}

} // namespace

Look lookFor(const QTextDocument* doc)
{
    Look          look;
    QTextDocument probe;
    probe.setUndoRedoEnabled(false);
    if (doc)
        probe.setDefaultStyleSheet(doc->defaultStyleSheet());
    probe.setHtml(QString::fromLatin1("<p>y<a href=\"https://example.com\">x</a>y</p>"));
    QTextCharFormat link;
    QTextCharFormat text;
    bool            found = false;
    for (auto it = probe.begin().begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        if (f.text() == QLatin1String("x")) {
            link  = f.charFormat();
            found = true;
        } else if (f.text() == QLatin1String("y")) {
            text = f.charFormat();
        }
    }
    const QMap<int, QVariant> linkProperties = link.properties();
    const QMap<int, QVariant> textProperties = text.properties();
    for (auto it = linkProperties.constBegin(); it != linkProperties.constEnd(); ++it) {
        if (it.key() == QTextFormat::AnchorHref || it.key() == QTextFormat::AnchorName)
            continue;
        if (!textProperties.contains(it.key()) || textProperties.value(it.key()) != it.value()) {
            look.set.insert(it.key(), it.value());
            look.metric = look.metric || isMetric(it.key());
        }
    }
    for (auto it = textProperties.constBegin(); it != textProperties.constEnd(); ++it) {
        if (!linkProperties.contains(it.key())) {
            look.clear.append(it.key());
            look.metric = look.metric || isMetric(it.key());
        }
    }
    if (!found || !look.set.contains(QTextFormat::IsAnchor))
        look.set.insert(QTextFormat::IsAnchor, true);
    return look;
}

QVector<Link> linksIn(const QTextBlock& block, const QString& mentionNick)
{
    QVector<Link> out;
    if (!block.isValid())
        return out;
    const QString text = block.text();
    if (!autolink::mayHold(text))
        return out;
    const replydoc::Message m = replydoc::parseBlock(block);
    if (m.block < 0)
        return out; // not a chat message: a status line, a day line, one of TS Media's own lines
    const int bpos = block.position();
    const int from = m.textStart - bpos;
    if (from < 0 || from >= text.size())
        return out;
    // TeamSpeak's plain text of the message's text, up to its first file link.
    QBitArray eligible(text.size(), false);
    int       end = text.size();
    bool      any = false;
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        if (!f.isValid())
            continue;
        const int a = f.position() - bpos;
        const int z = a + f.length();
        if (z <= from)
            continue;
        const QTextCharFormat format = f.charFormat();
        if (isFileLink(format)) {
            end = a;
            break; // a TS Media media link: what follows is its note
        }
        if (!isPlainText(format))
            continue;
        for (int k = qMax(a, from); k < z; ++k)
            eligible.setBit(k);
        any = true;
    }
    if (!any)
        return out;
    // Never inside a raw text spoiler pair: an anchor there would keep the pair from being hidden (the spoiler's pass
    // reads only TeamSpeak's text). The pairs of the message's text and those the spoilers' pass reads.
    if (textspoiler::mayHold(text)) {
        for (const textspoiler::Range& r : textspoiler::ranges(text.mid(from, end - from)))
            exclude(eligible, from + r.open, from + r.closeEnd);
        for (const textspoilerdoc::Pair& p : textspoilerdoc::rawPairs(block, m.textStart))
            exclude(eligible, p.open - bpos, p.closeEnd - bpos);
    }
    // Never in a poll message that is still its text (the poll's card takes it).
    const polldoc::Found poll = polldoc::parseBlock(block);
    if (poll.block >= 0 && !poll.collapsed)
        exclude(eligible, poll.from - bpos, poll.to - bpos);
    // Never over a mention of your nickname (the layout's pill and row mark come as they would without links).
    const QVector<QPair<int, int>> mentions = mentionNick.isEmpty() ? QVector<QPair<int, int>>() : layoutdoc::mentionRanges(text.mid(from, end - from), mentionNick);
    for (const autolink::Match& match : autolink::find(text, &eligible)) {
        bool mention = false;
        for (const QPair<int, int>& r : mentions)
            mention = mention || (from + r.first < match.end && from + r.second > match.start);
        if (!mention)
            out.append({block.blockNumber(), bpos + match.start, bpos + match.end, match.href});
    }
    return out;
}

int apply(QTextDocument* doc, const QVector<Link>& links, const Look& look)
{
    if (!doc)
        return 0;
    struct Change {
        int             from = 0;
        int             to   = 0;
        QTextCharFormat format;
    };
    QVector<Change> changes;
    int             made = 0;
    for (const Link& link : links) {
        const QTextBlock block = doc->findBlock(link.start);
        if (!block.isValid() || link.end <= link.start || link.end > block.position() + block.length() - 1 || link.href.isEmpty()
            || link.href.contains(QLatin1String("ts3file"), Qt::CaseInsensitive))
            continue;
        QVector<Change> mine;
        bool            ok      = true;
        int             covered = link.start;
        for (auto it = block.begin(); !it.atEnd() && ok; ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid())
                continue;
            const int a = qMax(link.start, f.position());
            const int z = qMin(link.end, f.position() + f.length());
            if (a >= z)
                continue;
            const QTextCharFormat before = f.charFormat();
            if (!isPlainText(before) || a != covered) {
                ok = false; // changed since it was read
                break;
            }
            covered            = z;
            QTextCharFormat to = before;
            for (auto p = look.set.constBegin(); p != look.set.constEnd(); ++p)
                to.setProperty(p.key(), p.value());
            for (const int id : look.clear)
                to.clearProperty(id);
            to.setAnchor(true);
            to.setAnchorHref(QString(link.href)); // a copy: Qt's heap
            // The colour is new: dark mode's way back for the text before is kept inside kAutoBefore only.
            to.clearProperty(darkchat::kOriginal);
            to.setProperty(kAutoLink, 1);
            to.setProperty(kAutoBefore, static_cast<QVariant>(QTextFormat(before)));
            mine.append({a, z, to});
        }
        if (!ok || covered != link.end || mine.isEmpty())
            continue;
        changes += mine;
        ++made;
    }
    QTextCursor c(doc);
    for (const Change& change : qAsConst(changes)) {
        c.setPosition(change.from);
        c.setPosition(change.to, QTextCursor::KeepAnchor);
        c.setCharFormat(change.format);
    }
    return made;
}

int giveBack(QTextDocument* doc, QTextEdit* view)
{
    if (!doc)
        return 0;
    struct Back {
        int             from = 0;
        int             to   = 0;
        QTextCharFormat format;
    };
    QVector<Back> fragments;
    QVector<int>  blocks; // block positions whose character format is one of ours
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        if (isAutoLink(b.charFormat()))
            blocks.append(b.position());
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (f.isValid() && isAutoLink(f.charFormat()))
                fragments.append({f.position(), f.position() + f.length(), teamSpeakFormat(f.charFormat())});
        }
    }
    if (!fragments.isEmpty() || !blocks.isEmpty()) {
        QTextCursor batch(doc);
        batch.beginEditBlock();
        QTextCursor c(doc);
        for (const Back& back : qAsConst(fragments)) {
            c.setPosition(back.from);
            c.setPosition(back.to, QTextCursor::KeepAnchor);
            c.setCharFormat(back.format);
        }
        for (const int position : qAsConst(blocks)) {
            QTextCursor bc(doc);
            bc.setPosition(position);
            bc.setBlockCharFormat(teamSpeakFormat(bc.blockCharFormat()));
        }
        batch.endEditBlock();
    }
    // The view's current format (what TeamSpeak's next line copies) when it is one of ours; never over a selection.
    if (view && view->document() == doc && !view->textCursor().hasSelection() && isAutoLink(view->currentCharFormat()))
        view->setCurrentCharFormat(teamSpeakFormat(view->currentCharFormat()));
    return fragments.size();
}

QVector<Link> ours(const QTextBlock& block)
{
    QVector<Link> out;
    for (auto it = block.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        if (!f.isValid() || !isAutoLink(f.charFormat()))
            continue;
        const QString href = f.charFormat().anchorHref();
        if (!out.isEmpty() && out.last().end == f.position() && out.last().href == href) {
            out.last().end = f.position() + f.length();
            continue;
        }
        out.append({block.blockNumber(), f.position(), f.position() + f.length(), href});
    }
    return out;
}

int count(const QTextDocument* doc)
{
    int n = 0;
    if (!doc)
        return n;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next())
        n += ours(b).size();
    return n;
}

} // namespace autolinkdoc
