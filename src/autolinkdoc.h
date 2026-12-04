#pragma once

// 2.7.5: bare web addresses (autolink.h) as links in TeamSpeak's chat documents (QtGui only, like replydoc.h and
// textspoilerdoc.h: the tests run it on documents built like TeamSpeak's). ChatAutoLink (chatautolink.h) decides when.
//
// A link of ours is a real anchor in TeamSpeak's document: the address's fragments get IsAnchor, an AnchorHref of
// "https://" + the host in ACE form + the rest as typed, and exactly the properties Qt's HTML import gives TeamSpeak's
// own "<a href>" over plain text under the document's style sheet and the application palette (Look). So it looks like
// TeamSpeak's links in every skin and is clicked, hovered, right clicked and copied the way they are: TeamSpeak's own
// click and menu handling read the anchor. The text never changes. Each fragment keeps its format before (kAutoBefore),
// which giveBack() puts back exactly.
//
// Where: only a chat message's text (replydoc::parseBlock: from its text start, after a quote line, up to its first
// TS Media file link), only TeamSpeak's plain text there (no anchor, picture, object, HD emoji or property of another TS
// Media module, except a revealed text spoiler's text), never inside a raw text spoiler pair (a link there would keep
// the spoiler from hiding) and never in a raw poll message.
//
// Readers that must not take ours for TeamSpeak's (link previews, polls, reply quotes) ask isAutoLink(); modules that
// keep TeamSpeak's runs keep teamSpeakFormat(), so nothing brings one of our anchors back after we gave it back.

#include <QMap>
#include <QString>
#include <QTextCharFormat>
#include <QTextFormat>
#include <QVariant>
#include <QVector>

class QTextBlock;
class QTextDocument;
class QTextEdit;

namespace autolinkdoc {

// Free in every chat document of ours: 0x74f0-0x74ff (other modules: 0x7450-0x74e0).
constexpr int kAutoLink   = QTextFormat::UserProperty + 0x74f0; // int 1 on our anchor's fragments
constexpr int kAutoBefore = QTextFormat::UserProperty + 0x74f1; // QTextFormat: the fragment's format before

inline bool isAutoLink(const QTextFormat& format)
{
    return format.hasProperty(kAutoLink);
}

// TeamSpeak's own format of a fragment: one of ours without our link (its format before), any other as it is.
inline QTextCharFormat teamSpeakFormat(const QTextCharFormat& format)
{
    if (!isAutoLink(format))
        return format;
    return qvariant_cast<QTextFormat>(format.property(kAutoBefore)).toCharFormat();
}

// What an "<a href>" adds over the plain text around it in a document (its style sheet and the application palette).
struct Look {
    QMap<int, QVariant> set;    // properties the link has with another value than the text (IsAnchor included)
    QVector<int>        clear;  // properties the text has and the link hasn't
    bool                metric = false; // one of them changes the text's size (a skin's link rule with a font)
};
Look lookFor(const QTextDocument* doc);

struct Link {
    int     block = -1;
    int     start = 0; // document positions
    int     end   = 0;
    QString href;
};
// The bare addresses of block that may become links now (none in what is linked already). mentionNick: your nickname
// where the chat layout marks mentions of it (layoutdoc::mentionRanges): an address over a mention of it stays text, so
// the layout's mention pill and row mark come as without links.
QVector<Link> linksIn(const QTextBlock& block, const QString& mentionNick = QString());
// Makes links (from linksIn of the document as it is) into anchors with look, in the caller's edit block. A link over a
// fragment that changed since is skipped, and so is one whose href holds "ts3file" (TS Media's readers of media links
// look for it; autolink::find never gives one). Returns how many were made.
int apply(QTextDocument* doc, const QVector<Link>& links, const Look& look);
// Every anchor of ours back to the format before, also the block character formats TeamSpeak copied from one (a new
// line after a message that ends with a link) and the view's current character format; one edit block. Returns how
// many fragments.
int giveBack(QTextDocument* doc, QTextEdit* view = nullptr);
// How many links of ours (adjacent fragments with one href are one).
int count(const QTextDocument* doc);
// Our links of a block: "text -> href" (tests, the live-test driver).
QVector<Link> ours(const QTextBlock& block);

} // namespace autolinkdoc
