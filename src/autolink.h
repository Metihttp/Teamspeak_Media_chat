#pragma once

// 2.7.5: bare web addresses in a chat message ("example.com", "discord.gg/abc", "shop.example.co.uk/item") found in its
// text, so the chat can show them as links (autolinkdoc.h, chatautolink.h). TeamSpeak itself makes links only of text
// with a scheme ("https://...") or "www."; this finds the rest. Pure (QtCore only); nothing here touches the network.
//
// A match is a host of at least two labels whose last label is a known top-level domain (autolinktlds.inc: the ASCII
// names of the Mozilla Public Suffix List's copy named there), then an optional ":port" and an optional path, query or
// fragment. Its href is "https://" + the host in ACE form (lower case) + the port and the rest exactly as typed; the
// text shown never changes. Not a match: e-mail addresses, IP addresses, version numbers and other numbers, a word glued
// to letters or digits of any script (Persian and Arabic included, also through a soft hyphen or a zero width
// character), a host whose labels mix scripts, an internationalized top-level domain, text that an explicit bidi
// embedding, override or isolate holds (from it to the control that closes it, or to the end), a TeamSpeak server's
// address (TeamSpeak's own ports, or a first label "ts", "ts3", "ts5" or "teamspeak" with a port), an href holding
// "ts3file" (what TS Media's media links are found by), and, written bare (no "www.", no port, no path): a file name
// ending in a common file extension that is also a top-level domain (fileTlds) or a top-level domain written
// capitalized ("Hello.How": a missing space after a full stop). When the last label is no top-level domain or a bare
// capitalized one and the label before it is one, the host ends there ("example.com.Thanks"). A path ends at a closing
// tag ("[/") or a text spoiler's opening marker; a ZWNJ between two Persian or Arabic letters is part of it.
// Every character is read a bounded number of times (crafted texts stay as cheap as any).

#include <QBitArray>
#include <QString>
#include <QStringView>
#include <QVector>

namespace autolink {

constexpr int kMaxText    = 16384; // UTF-16 units of a text read at most
constexpr int kMaxMatches = 32;    // matches per text at most
constexpr int kMaxHref    = 2048;  // a longer href is no link

struct Match {
    int     start = 0; // UTF-16 index of the first character
    int     end   = 0; // ... after the last one
    QString href;
};

// The cheap test before any work: a '.' with a label character before it and an ASCII letter after it.
bool mayHold(const QString& text);
// The bare web addresses of text, in order. eligible (optional, indexed like text): a match must lie wholly on true bits
// (the characters around it are still read as its neighbours).
QVector<Match> find(const QString& text, const QBitArray* eligible = nullptr);

// A known top-level domain (ASCII, any case).
bool isTld(QStringView name);
int  tldCount();
// The top-level domains a bare address may not end with (a file name more often than a site): "java md mov ps py sc sh
// so zip", separated by spaces.
const char* fileTlds();

} // namespace autolink
