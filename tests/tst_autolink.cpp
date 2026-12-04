// 2.7.5: bare web addresses in TeamSpeak-like chats become links (tests/tschat.h; made-up names and IANA-reserved
// example.* addresses only).
//  * autolink: the detector's corpus (Latin, Persian, Arabic, other scripts, file names, sentences, bounds), the table of
//    top-level domains.
//  * autolinkdoc: a link of ours looks exactly like TeamSpeak's own link (its skin, a dark-mode sheet, sheets without an
//    underline or with a bold link, a palette's link colour; inside bold, coloured and italic text); where it may link
//    (never a header, a status, day or welcome line, TS Media's own lines, a quote line, a raw or hidden spoiler, a raw
//    poll, a media link's note; a revealed spoiler and text next to TeamSpeak's links and emoji yes); every reader of a
//    message reads it as before (text, keys, TeamSpeak's links, polls, quotes, copies); round trips with dark mode, the
//    layout, spoilers and emoji give TeamSpeak's document back exactly; the click path to QDesktopServices (a test
//    handler, never a browser); the reader's place.
//  * ChatAutoLink on a QTextBrowser chat: a new line is linked before the layout's step, history in bounded steps, a
//    document swap, the layout told about blocks it styled first, nothing pending and everything given back at unload.
//  * The cost on a 5,000-message history.

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QFile>
#include <QMouseEvent>
#include <QPointer>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTimer>
#include <QUrl>
#include <QtTest>

#include <climits>
#include <cstring>

#include "autolink.h"
#include "autolinkdoc.h"
#include "chatautolink.h"
#include "chatemoji.h"
#include "chatscroll.h"
#include "darkchat.h"
#include "darkpalette.h"
#include "emojiformat.h"
#include "layoutart.h"
#include "layoutdoc.h"
#include "layoutformat.h"
#include "linkpreview/linkdoc.h"
#include "polldoc.h"
#include "polls.h"
#include "replies.h"
#include "replydoc.h"
#include "testmain.h"
#include "textreactdoc.h"
#include "textspoiler.h"
#include "textspoilerdoc.h"
#include "tschat.h"

namespace tldtable {
#include "autolinktlds.inc"
}

namespace {

struct CorpusRow {
    int         n;
    const char* text;   // UTF-8
    const char* expect; // "linked\thref" lines
};

// design.md 3.4 (the 2.7.5 design's corpus, the site's name made up), checked against the design's prototype.
const CorpusRow kCorpus[] = {
    {1, "shopname.com", "shopname.com\thttps://shopname.com"},
    {2, "check shopname.com", "shopname.com\thttps://shopname.com"},
    {3, "shopname.com is cheap", "shopname.com\thttps://shopname.com"},
    {4, "Shopname.com", "Shopname.com\thttps://shopname.com"},
    {5, "SHOPNAME.COM", "SHOPNAME.COM\thttps://shopname.com"},
    {6, "visit shopname.ir today", "shopname.ir\thttps://shopname.ir"},
    {7, "shop.example.co.uk", "shop.example.co.uk\thttps://shop.example.co.uk"},
    {8, "a.b.c.example.com", "a.b.c.example.com\thttps://a.b.c.example.com"},
    {9, "my-site.net", "my-site.net\thttps://my-site.net"},
    {10, "4k.tv", "4k.tv\thttps://4k.tv"},
    {11, "x.com", "x.com\thttps://x.com"},
    {12, "socket.io", "socket.io\thttps://socket.io"},
    {13, "example.xyz example.top example.online", "example.xyz\thttps://example.xyz\nexample.top\thttps://example.top\nexample.online\thttps://example.online"},
    {14, "www.shopname.com", "www.shopname.com\thttps://www.shopname.com"},
    {15, "WWW.SHOPNAME.COM", "WWW.SHOPNAME.COM\thttps://www.shopname.com"},
    {16, "discord.gg/abc123", "discord.gg/abc123\thttps://discord.gg/abc123"},
    {17, "youtu.be/dQw4w9WgXcQ", "youtu.be/dQw4w9WgXcQ\thttps://youtu.be/dQw4w9WgXcQ"},
    {18, "t.me/somechannel", "t.me/somechannel\thttps://t.me/somechannel"},
    {19, "github.com/user/repo#readme", "github.com/user/repo#readme\thttps://github.com/user/repo#readme"},
    {20, "example.com/path?q=1&b=2", "example.com/path?q=1&b=2\thttps://example.com/path?q=1&b=2"},
    {21, "example.com:8080", "example.com:8080\thttps://example.com:8080"},
    {22, "example.com:8080/x", "example.com:8080/x\thttps://example.com:8080/x"},
    {23, "example.com:99999", "example.com\thttps://example.com"},
    {24, "example.com: the best", "example.com\thttps://example.com"},
    {25, "example.com/", "example.com/\thttps://example.com/"},
    {26, "example.com/...", "example.com/\thttps://example.com/"},
    {27, "example.com?", "example.com\thttps://example.com"},
    {28, "example.com?ref=1", "example.com?ref=1\thttps://example.com?ref=1"},
    {29, "example.com#top", "example.com#top\thttps://example.com#top"},
    {30, "a.com/b.com", "a.com/b.com\thttps://a.com/b.com"},
    {31, "en.wikipedia.org/wiki/Foo_(bar)", "en.wikipedia.org/wiki/Foo_(bar)\thttps://en.wikipedia.org/wiki/Foo_(bar)"},
    {32, "(see en.wikipedia.org/wiki/Foo)", "en.wikipedia.org/wiki/Foo\thttps://en.wikipedia.org/wiki/Foo"},
    {33, "Go to shopname.com.", "shopname.com\thttps://shopname.com"},
    {34, "shopname.com, then", "shopname.com\thttps://shopname.com"},
    {35, "shopname.com!!!", "shopname.com\thttps://shopname.com"},
    {36, "(shopname.com)", "shopname.com\thttps://shopname.com"},
    {37, "[shopname.com]", "shopname.com\thttps://shopname.com"},
    {38, "\"shopname.com\"", "shopname.com\thttps://shopname.com"},
    {39, "'shopname.com'", "shopname.com\thttps://shopname.com"},
    {40, "shopname.com's prices", "shopname.com\thttps://shopname.com"},
    {41, "example.com/abc'", "example.com/abc\thttps://example.com/abc"},
    {42, "a.com,b.com", "a.com\thttps://a.com\nb.com\thttps://b.com"},
    {43, "<shopname.com>", "shopname.com\thttps://shopname.com"},
    {44, "\u0633\u0627\u06CC\u062A shopname.com \u0631\u0648 \u0628\u0628\u06CC\u0646", "shopname.com\thttps://shopname.com"},
    {45, "\u00ABshopname.com\u00BB", "shopname.com\thttps://shopname.com"},
    {46, "shopname.com\u061F", "shopname.com\thttps://shopname.com"},
    {47, "shopname.com\u060C \u0627\u0631\u0632\u0648\u0646\u0647", "shopname.com\thttps://shopname.com"},
    {48, "shopname.com\u200C\u0631\u0648 \u0628\u0628\u06CC\u0646", "shopname.com\thttps://shopname.com"},
    {49, "\u200Fshopname.com\u200F", "shopname.com\thttps://shopname.com"},
    {50, "\u0633\u0627\u06CC\u062Ashopname.com", ""},
    {51, "shopname.com\u0631\u0648", ""},
    {52, "\u0645\u062B\u0644\u0627\u064B shopname.com/\u0641\u0631\u0648\u0634", "shopname.com/\u0641\u0631\u0648\u0634\thttps://shopname.com/\u0641\u0631\u0648\u0634"},
    {53, "\u0633\u0627\u06CC\u062A.com", "\u0633\u0627\u06CC\u062A.com\thttps://xn--mgbgz72d.com"},
    {54, "\u0632\u0648\u0631\u0648\u0627 \u0645\u0648\u0642\u0639\u0646\u0627 example.org \u0627\u0644\u0622\u0646", "example.org\thttps://example.org"},
    {55, "\u0633\u0644\u0627\u0645.\u062E\u0648\u0628\u06CC", ""},
    {56, "\u06F1\u06F2\u06F3.com", ""},
    {57, "www.shopname.ir \u0631\u0648 \u0628\u0627\u0632 \u06A9\u0646", "www.shopname.ir\thttps://www.shopname.ir"},
    {58, "b\u00FCcher.de", "b\u00FCcher.de\thttps://xn--bcher-kva.de"},
    {59, "\u043F\u0440\u0438\u043C\u0435\u0440.com", "\u043F\u0440\u0438\u043C\u0435\u0440.com\thttps://xn--e1afmkfd.com"},
    {60, "xn--bcher-kva.de", "xn--bcher-kva.de\thttps://xn--bcher-kva.de"},
    {61, "p\u0430ypal.com", ""},
    {62, "\u0441\u0430\u0439\u0442.\u0440\u0444", ""},
    {63, "user@example.com", ""},
    {64, "first.last@example.com", ""},
    {65, "mail me: a.b@c.io", ""},
    {66, "192.168.1.1", ""},
    {67, "1.1.1.1:53", ""},
    {68, "localhost:8080", ""},
    {69, "2.7.4", ""},
    {70, "v2.7.4", ""},
    {71, "1.5.6-beta", ""},
    {72, "TS3.6.2", ""},
    {73, "3.14", ""},
    {74, "meet at 5.pm", ""},
    {75, "e.g. this", ""},
    {76, "i.e. that", ""},
    {77, "a.k.a. Bob", ""},
    {78, "U.S.A.", ""},
    {79, "wait...what", ""},
    {80, ".com", ""},
    {81, "shopname .com", ""},
    {82, "shopname. com", ""},
    {83, "shopname.c", ""},
    {84, "shopname.comm", ""},
    {85, "foo_bar.com", ""},
    {86, "shopname.com_backup", ""},
    {87, "-foo.com", ""},
    {88, "#shopname.com", ""},
    {89, "https://shopname.com", ""},
    {90, "(https://shopname.com)", ""},
    {91, "readme.md", ""},
    {92, "script.py", ""},
    {93, "archive.zip", ""},
    {94, "clip.mov", ""},
    {95, "install.sh", ""},
    {96, "Main.java", ""},
    {97, "libfoo.so", ""},
    {98, "notes.txt", ""},
    {99, "photo.png", ""},
    {100, "setup.exe", ""},
    {101, "FILE.ZIP", ""},
    {102, "www.readme.md", "www.readme.md\thttps://www.readme.md"},
    {103, "mysite.md/page", "mysite.md/page\thttps://mysite.md/page"},
    {104, "main.rs", "main.rs\thttps://main.rs"},
    {105, "character.ai", "character.ai\thttps://character.ai"},
    {106, "allegro.pl", "allegro.pl\thttps://allegro.pl"},
    {107, "Hello.How are you", ""},
    {108, "ok.It works", ""},
    {109, "shopname.Com", ""},
    {110, "hi.how are you", "hi.how\thttps://hi.how"},
    {111, "ok.now", "ok.now\thttps://ok.now"},
    {112, "ok.so", ""},
    {113, "node.js and vue.js", ""},
    {114, "ASP.NET", "ASP.NET\thttps://asp.net"},
    {115, "\U0001F600shopname.com\U0001F600", "shopname.com\thttps://shopname.com"},
    {116, "\uFFFCshopname.com\uFFFC", "shopname.com\thttps://shopname.com"},
    {117, "shopname.com\u2028next line", "shopname.com\thttps://shopname.com"},
    {118, "\U0001D400shopname.com", ""},
    {119, "notion.so", ""},
    {120, "notion.so/page", "notion.so/page\thttps://notion.so/page"},
    {121, "about.me", "about.me\thttps://about.me"},
    {122, "this.is fine", "this.is\thttps://this.is"},
    {123, "x.com/@user", "x.com/@user\thttps://x.com/@user"},
    {124, "example.com/a|b", "example.com/a\thttps://example.com/a"},
    {125, "example.com/{x}", "example.com/\thttps://example.com/"},
    {126, "example.com/a\\b", "example.com/a\thttps://example.com/a"},
    {127, "example.com/path\U0001F600", "example.com/path\thttps://example.com/path"},
    {128, "example.com/\u00ABx\u00BB", "example.com/\thttps://example.com/"},
    {129, "shopname.com\u2019s prices", "shopname.com\thttps://shopname.com"},
    {130, "example.com/\u0641\u0631\u0648\u0634\u060C\u0627\u0631\u0632\u0627\u0646", "example.com/\u0641\u0631\u0648\u0634\thttps://example.com/\u0641\u0631\u0648\u0634"},
    {131, "\u0622\u062F\u0631\u0633: shopname.ir/\u0641\u0631\u0648\u0634\u06AF\u0627\u0647\u061F", "shopname.ir/\u0641\u0631\u0648\u0634\u06AF\u0627\u0647\thttps://shopname.ir/\u0641\u0631\u0648\u0634\u06AF\u0627\u0647"},
    {132, "example.com/a\u200Cb", "example.com/a\thttps://example.com/a"},
    {133, "user.github.io/repo", "user.github.io/repo\thttps://user.github.io/repo"},
    {134, "github.io", "github.io\thttps://github.io"},
    {135, "192.168.0.1:8080/x", ""},
    {136, "localhost", ""},
    {137, "ex-.com", ""},
    {138, "a.b", ""},
    {139, "example.com..", "example.com\thttps://example.com"},
    {140, "wait...shopname.com", ""},
    {141, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.com", ""},
    {142, "WWW.Example.Com", "WWW.Example.Com\thttps://www.example.com"},
    {143, "Example.Com", ""},
    {144, "Example.COM", "Example.COM\thttps://example.com"},
    {145, "shopname.com:8080:9090", "shopname.com\thttps://shopname.com"},
    {146, "(shopname.com/a_(b))", "shopname.com/a_(b)\thttps://shopname.com/a_(b)"},
    {147, "shopname.com/a)", "shopname.com/a\thttps://shopname.com/a"},
    {148, "[spoiler]shopname.com[/spoiler]", "shopname.com\thttps://shopname.com"},
    {149, "index.html app.js data.json", ""},
    {150, "Main.java and main.cpp", ""},
    {151, "site.ir/?q=\u062A\u0633\u062A&x=1", "site.ir/?q=\u062A\u0633\u062A&x=1\thttps://site.ir/?q=\u062A\u0633\u062A&x=1"},
    {152, "go to shop.example.co.uk/item#5.", "shop.example.co.uk/item#5\thttps://shop.example.co.uk/item#5"},
    {153, "shopname.com\tnext", "shopname.com\thttps://shopname.com"},
    {154, "\u0627\u0631\u0632\u0648\u0646\u0647:shopname.com", ""},
    {155, "\u0627\u0631\u0632\u0648\u0646\u0647: shopname.com", "shopname.com\thttps://shopname.com"},
    {156, "http:shopname.com", ""},
    {157, "shopname.com\u202Emoc.live", "shopname.com\thttps://shopname.com"},
    {158, "pay.shopname.com@evil.example", ""},
    {159, "vote at example.org/p#tsmpoll1-0123456789abcdef-2s-1", ""},
    {160, "see example.com/#TSMupd-1 now", ""},
    {161, "example.com/#tsx-1", "example.com/#tsx-1\thttps://example.com/#tsx-1"},
    // 2.7.5 review: "ts3file" anywhere in the href (TS Media's file links are found by it): never ours.
    {162, "the tool is at github.com/someone/ts3file-browser and it works", ""},
    {163, "look example.com/ts3filex?serverUID=abc123&channel=1&filename=cat.png&port=9987&tsm=2 secret words after it", ""},
    {164, "ts3file.example.com and example.org/a?b=TS3File", ""},
    // Explicit embeddings, overrides and isolates (written "<U+...>": the compiler warns of unclosed ones in a literal):
    // only what one still holds is never linked (a nickname or a word in an isolate before the address is closed again).
    {165, "<U+2068>Ali<U+2069>: see shopname.com", "shopname.com\thttps://shopname.com"},
    {166, "سلام <U+2068>علی<U+2069> سایت shopname.com", "shopname.com\thttps://shopname.com"},
    {167, "<U+202E>abc<U+202C> shopname.com", "shopname.com\thttps://shopname.com"},
    {168, "<U+202E>abc shopname.com", ""},
    {169, "<U+2067>x<U+202C> shopname.com", ""},
    {170, "<U+202B>x<U+2069> shopname.com", ""},
    {171, "<U+2066>a<U+202B>b<U+2069> shopname.com", "shopname.com\thttps://shopname.com"},
    {172, "shopname.com <U+2066>example.net<U+2069> example.org", "shopname.com\thttps://shopname.com\nexample.org\thttps://example.org"},
    // A link starts on a letter or digit, never on an emoji's variation selector or keycap, never in the middle of a word
    // that an invisible character splits.
    {173, "❤️example.com", "example.com\thttps://example.com"},
    {174, "1️⃣example.com", "example.com\thttps://example.com"},
    {175, "exam­ple.com", ""},
    {176, "exa‍mple.com", ""},
    {177, "exa​mple.com", ""},
    {178, "see ​example.com", "example.com\thttps://example.com"},
    {179, "\U0001F44D\U0001F3FDexample.com", "example.com\thttps://example.com"},
    {180, "سایت‌shopname.com", ""},
    // A ZWNJ inside a Persian or Arabic word of a path is part of it.
    {181, "shopname.ir/ثبت‌نام", "shopname.ir/ثبت‌نام\thttps://shopname.ir/ثبت‌نام"},
    {182, "shopname.ir/ثبت‌ نام", "shopname.ir/ثبت\thttps://shopname.ir/ثبت"},
    // TeamSpeak server addresses (TeamSpeak's ports, a ts host with a port) are no web pages.
    {183, "connect to ts.example.com:9987", ""},
    {184, "voice.example.com:9987", ""},
    {185, "example.com:10011 example.com:30033/x example.com:41144", ""},
    {186, "ts3.example.com:9988", ""},
    {187, "ts.example.com", "ts.example.com\thttps://ts.example.com"},
    {188, "example.com:9988", "example.com:9988\thttps://example.com:9988"},
    // A missing space after the address's full stop.
    {189, "Visit example.com.Thanks", "example.com\thttps://example.com"},
    {190, "see example.com.and more", "example.com\thttps://example.com"},
    {191, "example.com.It works", "example.com\thttps://example.com"},
    {192, "go example.com.it's cheap", "example.com.it\thttps://example.com.it"},
    {193, "readme.md.Thanks", ""},
    {194, "ارزونه.shopname.com", ""},
    {195, "shop.سایت.com", ""},
    // A path ends at a closing tag ("[/") and at a text spoiler's opening marker.
    {196, "[img]example.com/a.png[/img]", "example.com/a.png\thttps://example.com/a.png"},
    {197, "[url]example.com/x[/url]", "example.com/x\thttps://example.com/x"},
    {198, "example.com/x[spoiler]y[/spoiler]", "example.com/x\thttps://example.com/x"},
    {199, "example.com/a[/b", "example.com/a\thttps://example.com/a"},
    {200, "example.com/?f[status]=open", "example.com/?f[status]=open\thttps://example.com/?f[status]=open"},
    {201, "[spoiler]example.com/secret[/spoiler]", "example.com/secret\thttps://example.com/secret"},
};

const QString kAlice = QStringLiteral("q0Xn6Alice+00000/000000000=");
const QString kBob   = QStringLiteral("q0Xn6Bob00000000000000000+=");

QString a(const char* s)
{
    return QString::fromUtf8(s);
}

// A corpus row's text: UTF-8, "<U+XXXX>" for a bidi control.
QString rowText(const char* s)
{
    QString out = QString::fromUtf8(s);
    for (int at = out.indexOf(QLatin1String("<U+")); at >= 0; at = out.indexOf(QLatin1String("<U+"), at + 1)) {
        bool      ok = false;
        const int c  = out.midRef(at + 3, 4).toInt(&ok, 16);
        if (ok && at + 7 < out.size() && out.at(at + 7) == QLatin1Char('>'))
            out.replace(at, 8, QChar(c));
    }
    return out;
}

// TeamSpeak's light chat skin as far as links go (its default_chat.qss has no rule for a plain "a").
const char kLightSheet[] = "p { padding: 0px; margin: 0px; }\n"
                           ".TextMessage_UserLink { color: #002f5d; font-weight: bold; text-decoration: none; }\n"
                           ".TextMessage_ChannelLink, .TextMessage_ServerLink, .TextMessage_OfflineLink { color: #002f5d; font-weight: bold; text-decoration: none; }\n"
                           ".TextMessage_Time { color: #33597d; font-weight: normal; }\n"
                           ".TextMessage_Normal, .TextMessage_ClientJoined, .TextMessage_ClientLeft, .TextMessage_Connected { color: #33597d; }\n"
                           ".TextMessage_Welcome, .TextMessage_Poke { color: #087d22; }\n";

QFont chatFont()
{
    QFont f(QStringLiteral("Segoe UI"));
    f.setPointSizeF(9.0);
    return f;
}

void setup(QTextDocument& doc, int width = 520)
{
    doc.setDefaultFont(chatFont());
    doc.setTextWidth(width);
    for (const char* name : {"MESSAGE_INCOMING", "MESSAGE_OUTGOING", "MESSAGE_INFO"}) {
        QImage icon(13, 13, QImage::Format_ARGB32_Premultiplied);
        icon.fill(QColor(0x43, 0x8b, 0xe8));
        doc.addResource(QTextDocument::ImageResource, QUrl(QStringLiteral("iconpath:%1?size=13x13").arg(QString::fromLatin1(name))), icon);
    }
}

void message(QTextDocument* doc, const tschat::Skin& s, const QString& bodyHtml, const QString& uid = kAlice, const QString& nick = QStringLiteral("Alice"),
             const QString& time = QStringLiteral("20:01:00"))
{
    tschat::append(doc, tschat::messageHtml(s, time, 17, uid, nick, bodyHtml));
}

// TeamSpeak's own link as 3.6.2 writes it: a plain anchor (the sheet and the palette give its look).
QString tsLink(const QString& url)
{
    return QStringLiteral("<a href=\"%1\">%2</a>").arg(url.toHtmlEscaped(), url.toHtmlEscaped());
}

// Every block's links found and made, newest first, in one edit block (what one step of ChatAutoLink does).
int linkAll(QTextDocument* doc)
{
    QVector<autolinkdoc::Link> links;
    for (QTextBlock b = doc->lastBlock(); b.isValid(); b = b.previous())
        links += autolinkdoc::linksIn(b);
    QTextCursor batch(doc);
    batch.beginEditBlock();
    const int made = autolinkdoc::apply(doc, links, autolinkdoc::lookFor(doc));
    batch.endEditBlock();
    return made;
}

// Our links of the document: "text -> href".
QStringList ourLinks(QTextDocument* doc)
{
    QStringList out;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        for (const autolinkdoc::Link& l : autolinkdoc::ours(b)) {
            QTextCursor c(doc);
            c.setPosition(l.start);
            c.setPosition(l.end, QTextCursor::KeepAnchor);
            out << c.selectedText() + QStringLiteral(" -> ") + l.href;
        }
    }
    return out;
}

int findText(QTextDocument* doc, const QString& text, int from = 0)
{
    return doc->find(text, from).selectionStart();
}

QTextCharFormat formatAt(QTextDocument* doc, int position)
{
    QTextCursor c(doc);
    c.setPosition(position);
    c.setPosition(position + 1, QTextCursor::KeepAnchor);
    return c.charFormat();
}

// A format's properties without the href and ours (what a link of ours must share with TeamSpeak's).
QMap<int, QVariant> lookProperties(QTextCharFormat f)
{
    f.clearProperty(QTextFormat::AnchorHref);
    f.clearProperty(autolinkdoc::kAutoLink);
    f.clearProperty(autolinkdoc::kAutoBefore);
    f.clearProperty(QTextFormat::ObjectIndex);
    return f.properties();
}

QString describe(const QMap<int, QVariant>& props)
{
    QStringList out;
    for (auto it = props.constBegin(); it != props.constEnd(); ++it) {
        QString value = it.value().toString();
        if (it.value().userType() == QMetaType::QBrush)
            value = qvariant_cast<QBrush>(it.value()).color().name(QColor::HexArgb);
        out << QStringLiteral("0x%1=%2").arg(it.key(), 0, 16).arg(value);
    }
    return out.join(QLatin1Char(' '));
}

// TeamSpeak's document as a reader sees it: every block's text with the runs of equal formats, its block format and
// block character format (an object's index as what it is: a picture given back gets an equal new object).
QStringList snapshot(QTextDocument* doc)
{
    const auto props = [doc](const QTextFormat& f) {
        QStringList out;
        const QMap<int, QVariant> map = f.properties();
        for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
            if (it.key() == QTextFormat::ObjectIndex) {
                QTextObject* o = doc->object(it.value().toInt());
                out << QStringLiteral("obj=%1").arg(o ? o->format().type() : -1);
                continue;
            }
            QString value;
            if (it.value().userType() == QMetaType::QTextFormat) {
                const QTextFormat inner = qvariant_cast<QTextFormat>(it.value());
                QStringList       parts;
                const QMap<int, QVariant> im = inner.properties();
                for (auto jt = im.constBegin(); jt != im.constEnd(); ++jt)
                    parts << QStringLiteral("%1:%2").arg(jt.key()).arg(jt.value().userType() == QMetaType::QBrush ? qvariant_cast<QBrush>(jt.value()).color().name(QColor::HexArgb) : jt.value().toString());
                value = QLatin1Char('[') + parts.join(QLatin1Char(',')) + QLatin1Char(']');
            } else if (it.value().userType() == QMetaType::QBrush) {
                value = qvariant_cast<QBrush>(it.value()).color().name(QColor::HexArgb);
            } else if (it.value().userType() == QMetaType::QVariantList) {
                value = QStringLiteral("list%1").arg(it.value().toList().size());
            } else {
                value = it.value().toString();
            }
            out << QStringLiteral("%1=%2").arg(it.key()).arg(value);
        }
        return out.join(QLatin1Char(','));
    };
    QStringList out;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        out << QStringLiteral("BLOCK {") + props(b.blockFormat()) + QStringLiteral("} {") + props(b.charFormat()) + QLatin1Char('}');
        QString         run;
        QTextCharFormat format;
        bool            any = false;
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid())
                continue;
            if (any && !(f.charFormat() == format)) {
                out << run + QStringLiteral(" {") + props(format) + QLatin1Char('}');
                run.clear();
            }
            format = f.charFormat();
            run += f.text();
            any = true;
        }
        if (any)
            out << run + QStringLiteral(" {") + props(format) + QLatin1Char('}');
    }
    return out;
}

QStringList diff(const QStringList& x, const QStringList& y)
{
    QStringList out;
    for (int i = 0; i < qMax(x.size(), y.size()) && out.size() < 6; ++i) {
        if (x.value(i) != y.value(i))
            out << QStringLiteral("#%1\n  want %2\n  got  %3").arg(i).arg(x.value(i), y.value(i));
    }
    return out;
}

layoutdoc::Env envFor(layoutart::Mode mode, bool dark, int width = 512)
{
    layoutdoc::Env env;
    env.mode         = mode;
    env.tokens       = layoutart::tokensFor(mode, chatFont(), false);
    env.colors       = layoutart::colorsFor(dark, dark ? QColor(0x2f, 0x31, 0x36) : QColor(Qt::white), dark ? QColor(0xdc, 0xdd, 0xde) : QColor(Qt::black),
                                            dark ? QColor(0x1c, 0xb0, 0xf4) : QColor(0x1c, 0x82, 0xcc));
    env.dpr          = 1.0;
    env.contentWidth = width;
    env.today        = QDate(2026, 10, 10);
    env.tag          = QStringLiteral("t");
    return env;
}

struct DarkMaps {
    darkchat::ColorMap forward;
    darkchat::ColorMap back;
};
DarkMaps darkMaps()
{
    const darkpalette::Tokens& t    = darkpalette::tokens();
    const auto                 from = darkchat::classLooks(QString::fromLatin1(kLightSheet), QColor(0x1c, 0x82, 0xcc));
    const auto                 to   = darkchat::classLooks(darkpalette::chatSheet(t), t.link);
    return {darkchat::buildMap(from, to, {}, t.window), darkchat::buildMap(to, from, {}, QColor())};
}

// The application palette's link colour for the duration of a test (Qt's HTML import gives a link that colour).
struct LinkColor {
    QPalette saved;
    explicit LinkColor(const QColor& color)
        : saved(QGuiApplication::palette())
    {
        QPalette p = saved;
        p.setColor(QPalette::Link, color);
        QGuiApplication::setPalette(p);
    }
    ~LinkColor() { QGuiApplication::setPalette(saved); }
};

// A chat widget like TeamSpeak's (setOpenLinks(false): its slot opens links), laid out on the offscreen platform.
struct Chat {
    QTextBrowser  browser;
    ChatAutoLink* links    = nullptr;
    bool          mutating = false;
    QList<int>    restyled;
    QString       nick; // the layout's nickname for mentions (empty: mentions off or the classic look)

    explicit Chat(int width = 700, int height = 500)
    {
        browser.setOpenLinks(false);
        browser.resize(width, height);
        setup(*browser.document(), width - 40);
        browser.show();
    }
    ~Chat() { delete links; }
    ChatAutoLink::Host host()
    {
        ChatAutoLink::Host h;
        h.othersMutating = [this] { return mutating; };
        h.setMutating    = [this](bool on) {
            const bool was = mutating;
            mutating       = on;
            return was;
        };
        h.linked      = [this](QTextBrowser*, int block) { restyled << block; };
        h.mentionNick = [this](QTextBrowser*) { return nick; };
        return h;
    }
    void attach()
    {
        links = new ChatAutoLink(host());
        links->attach(&browser);
    }
    void settle()
    {
        browser.document()->documentLayout()->documentSize();
        chatscroll::syncRange(&browser);
    }
    QTextDocument* doc() { return browser.document(); }
};

// 5,000 TeamSpeak-like messages, every tenth with two bare addresses.
void fillHistory(QTextDocument* doc, int messages, int every = 10)
{
    const tschat::Skin s = tschat::darkSkin();
    QTextCursor        c(doc);
    c.beginEditBlock();
    for (int i = 0; i < messages; ++i) {
        const QString time = QStringLiteral("%1:%2:%3").arg(10 + (i / 3600) % 12).arg((i / 60) % 60, 2, 10, QLatin1Char('0')).arg(i % 60, 2, 10, QLatin1Char('0'));
        QString       body = QStringLiteral("message %1 about the match tonight, the usual server, bring snacks").arg(i);
        if (i % every == 0)
            body += QStringLiteral(" see shop%1.example.com and example.org/page%1").arg(i);
        tschat::append(doc, tschat::messageHtml(s, time, 17 + i % 3, i % 2 ? kAlice : kBob, i % 2 ? QStringLiteral("Alice") : QStringLiteral("Bob"), tschat::escaped(body)));
    }
    c.endEditBlock();
}

} // namespace

class TestAutoLink : public QObject
{
    Q_OBJECT

  public slots:
    // The test's QDesktopServices handler for http and https while the click path runs (no browser is ever started).
    void openedUrl(const QUrl& url) { m_opened << url.toString(QUrl::FullyEncoded); }

  private:
    QStringList m_opened;

  private slots:
    void cleanup()
    {
        QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
        QDesktopServices::unsetUrlHandler(QStringLiteral("http"));
    }

    // ---- autolink ------------------------------------------------------------------------------------------------

    void corpus_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QStringList>("expect");
        for (const CorpusRow& row : kCorpus) {
            const QString expect = rowText(row.expect);
            QTest::newRow(QByteArray::number(row.n).constData()) << rowText(row.text) << (expect.isEmpty() ? QStringList() : expect.split(QLatin1Char('\n')));
        }
    }
    void corpus()
    {
        QFETCH(QString, text);
        QFETCH(QStringList, expect);
        QStringList got;
        for (const autolink::Match& m : autolink::find(text))
            got << text.mid(m.start, m.end - m.start) + QLatin1Char('\t') + m.href;
        QCOMPARE(got, expect);
        if (!expect.isEmpty())
            QVERIFY(autolink::mayHold(text));
    }

    void corpusSize() { QCOMPARE(int(sizeof(kCorpus) / sizeof(kCorpus[0])), 201); }

    void bounds()
    {
        // 33 addresses in one message: the first 32.
        QString many;
        for (int i = 0; i < 33; ++i)
            many += QStringLiteral("site%1.com ").arg(i);
        const QVector<autolink::Match> m = autolink::find(many);
        QCOMPARE(m.size(), autolink::kMaxMatches);
        QCOMPARE(m.last().href, QStringLiteral("https://site31.com"));
        // Nothing after 16,384 characters (also not one that runs across the limit).
        QString longText = QStringLiteral("first.com") + QString(autolink::kMaxText - 9 - 3, QLatin1Char(' ')) + QStringLiteral("ab.com late.com");
        QVERIFY(longText.size() > autolink::kMaxText);
        QCOMPARE(autolink::find(longText).size(), 1);
        // An href over 2,048 characters: no link.
        QCOMPARE(autolink::find(QStringLiteral("example.com/") + QString(2100, QLatin1Char('a'))).size(), 0);
        QCOMPARE(autolink::find(QStringLiteral("example.com/") + QString(2000, QLatin1Char('a'))).size(), 1);
        // Hostile texts stay cheap.
        for (const QString& unit : {QStringLiteral("a."), QStringLiteral("x."), QStringLiteral("a.b"), QStringLiteral("1."), QStringLiteral("\U0001F600.")}) {
            QString hostile;
            while (hostile.size() < 16000)
                hostile += unit;
            QElapsedTimer t;
            t.start();
            for (int i = 0; i < 4; ++i)
                autolink::find(hostile);
            QVERIFY2(t.nsecsElapsed() / 4 < 5000000, qPrintable(QStringLiteral("%1: %2 us").arg(unit).arg(t.nsecsElapsed() / 4000)));
        }
        // Crafted texts (2.7.5 review): closing brackets to trim, and many addresses inside one long rejected path, query
        // or fragment ("#tsm", an href over 2,048 characters, a last character that may not be linked). Each character
        // is read a bounded number of times: every one stays as cheap as the texts above.
        {
            const auto repeat = [](const QString& unit, int until) {
                QString out;
                while (out.size() + unit.size() <= until)
                    out += unit;
                return out;
            };
            QString chain = QStringLiteral("x.com?");
            for (int i = 0; i < 300; ++i)
                chain += QStringLiteral("(x.com?");
            chain += QStringLiteral("#tsm") + QString(5700, QLatin1Char(')'));
            const QString queries = repeat(QStringLiteral("a.com?"), 16300);
            struct Crafted {
                const char* name;
                QString     text;
                bool        lastIneligible;
            };
            const Crafted crafted[] = {
                {"x.com/ and 16,000 ')'", QStringLiteral("x.com/") + QString(16000, QLatin1Char(')')), false},
                {"x.com? (x.com? x300 #tsm ) x5700", chain, false},
                {"(x.com/ x2300", repeat(QStringLiteral("(x.com/"), 16100), false},
                {"x.com/ (x.com/ x1000 ) x9000", QStringLiteral("x.com/") + repeat(QStringLiteral("(x.com/"), 7000) + QString(9000, QLatin1Char(')')), false},
                {"a.com? chain #tsm", queries + QStringLiteral("#tsm"), false},
                {"a.com? chain, the last character not eligible", queries, true},
                {"(a.com/x) chain", repeat(QStringLiteral("(a.com/x)"), 16300), false},
                {"(x.com/#tsm chain", repeat(QStringLiteral("(x.com/#tsm"), 16300), false},
            };
            for (const Crafted& c : crafted) {
                QBitArray bits(c.text.size(), true);
                if (c.lastIneligible)
                    bits.clearBit(c.text.size() - 1);
                QElapsedTimer t;
                t.start();
                autolink::find(c.text, &bits);
                qint64 ns = t.nsecsElapsed();
                if (ns < 50000000) { // never four runs of a slow one
                    t.restart();
                    for (int i = 0; i < 4; ++i)
                        autolink::find(c.text, &bits);
                    ns = t.nsecsElapsed() / 4;
                }
                QVERIFY2(ns < 5000000, qPrintable(QStringLiteral("%1 (%2 characters): %3 us").arg(QString::fromLatin1(c.name)).arg(c.text.size()).arg(ns / 1000)));
            }
        }
        // eligible: a match must lie wholly on true bits.
        const QString text = QStringLiteral("see example.com now");
        QBitArray     bits(text.size(), true);
        QCOMPARE(autolink::find(text, &bits).size(), 1);
        bits.clearBit(6);
        QCOMPARE(autolink::find(text, &bits).size(), 0);
        QVERIFY(!autolink::mayHold(QStringLiteral("no address here. none")));
        QVERIFY(autolink::mayHold(QStringLiteral("x shop.ir")));
    }

    // Random texts of the characters that matter (address parts, punctuation, Persian letters and digits, emoji, lone
    // surrogates, U+FFFC, bidi and format marks): never a crash, matches in order and apart, inside the text, never over
    // white space or an object, hrefs https and bounded, and every match is found again on its own.
    void fuzz()
    {
        const QVector<QString> parts = {QStringLiteral("a"), QStringLiteral("Z"), QStringLiteral("7"), QStringLiteral("."), QStringLiteral(".."),
                                        QStringLiteral("-"), QStringLiteral("_"), QStringLiteral("/"), QStringLiteral(":"), QStringLiteral(":8080"),
                                        QStringLiteral("@"), QStringLiteral("#"), QStringLiteral("?"), QStringLiteral("("), QStringLiteral(")"),
                                        QStringLiteral(" "), QStringLiteral("\t"), QStringLiteral("com"), QStringLiteral("ir"), QStringLiteral("www."),
                                        QStringLiteral("zip"), QStringLiteral("example"), QStringLiteral("س"), QStringLiteral("۱"), QStringLiteral("ü"),
                                        QStringLiteral("п"), QStringLiteral("\U0001F600"), QString(QChar(0xD83D)), QString(QChar(0xDE00)),
                                        QString(QChar::ObjectReplacementCharacter), QString(QChar(0x200C)), QString(QChar(0x200F)),
                                        QString(QChar(0x202E)), QString(QChar(0x2028)), QStringLiteral("'"), QStringLiteral("\""), QStringLiteral(","),
                                        QStringLiteral("xn--"), QStringLiteral("%"), QStringLiteral("[spoiler]")};
        quint32 seed = 2750u;
        const auto next = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return seed >> 8;
        };
        int found = 0;
        for (int round = 0; round < 20000; ++round) {
            QString   text;
            const int n = 1 + int(next() % 24);
            for (int i = 0; i < n; ++i)
                text += parts.at(int(next() % uint(parts.size())));
            const QVector<autolink::Match> matches = autolink::find(text);
            QVERIFY(matches.size() <= autolink::kMaxMatches);
            int last = 0;
            for (const autolink::Match& m : matches) {
                QVERIFY2(m.start >= last && m.start < m.end && m.end <= text.size(), qPrintable(text));
                last = m.end;
                QVERIFY2(m.href.startsWith(QLatin1String("https://")) && m.href.size() <= autolink::kMaxHref, qPrintable(text));
                const QString linked = text.mid(m.start, m.end - m.start);
                for (const QChar c : linked)
                    QVERIFY2(!c.isSpace() && c != QChar::ObjectReplacementCharacter && c.unicode() != 0x202E, qPrintable(text));
                QVERIFY2(autolink::mayHold(text), qPrintable(text));
                QVERIFY2(QUrl(m.href).isValid(), qPrintable(m.href));
                // On its own it is the same address.
                const QVector<autolink::Match> alone = autolink::find(linked);
                QVERIFY2(alone.size() == 1 && alone.first().href == m.href, qPrintable(text));
                ++found;
            }
        }
        QVERIFY(found > 100);
    }

    void tlds()
    {
        const int count = int(sizeof(tldtable::kTlds) / sizeof(tldtable::kTlds[0]));
        QCOMPARE(count, 1292);
        QCOMPARE(autolink::tldCount(), count);
        for (int i = 0; i < count; ++i) {
            const char* name = tldtable::kTlds[i];
            for (const char* p = name; *p; ++p)
                QVERIFY2(*p >= 'a' && *p <= 'z', name);
            if (i > 0)
                QVERIFY2(std::strcmp(tldtable::kTlds[i - 1], name) < 0, name); // sorted, unique
            QVERIFY2(autolink::isTld(QString::fromLatin1(name)), name);
        }
        for (const char* yes : {"com", "ir", "xyz", "io", "gg", "me", "co", "uk", "COM", "Org", "online"})
            QVERIFY2(autolink::isTld(QString::fromLatin1(yes)), yes);
        for (const QString& no : {QStringLiteral("comm"), QStringLiteral("c"), QStringLiteral("рф"), QStringLiteral("localhost"), QStringLiteral("example"),
                                  QStringLiteral("test"), QStringLiteral("local"), QStringLiteral(""), QStringLiteral("co1")})
            QVERIFY2(!autolink::isTld(no), qPrintable(no));
        for (const QString& ext : QString::fromLatin1(autolink::fileTlds()).split(QLatin1Char(' ')))
            QVERIFY2(autolink::isTld(ext), qPrintable(ext)); // each is a TLD that a bare file name would otherwise make a link
        QFile inc(QString::fromUtf8(TSMEDIA_SOURCE_DIR "/src/autolinktlds.inc"));
        QVERIFY(inc.open(QIODevice::ReadOnly));
        const QString head = QString::fromUtf8(inc.read(600));
        QVERIFY(head.contains(QLatin1String("Public Suffix List")));
        QVERIFY(head.contains(QLatin1String("823beb1425def931c8b0b170a6bc33b424c3f9b0")));
        QVERIFY(head.contains(QLatin1String("1292 ASCII names")));
    }

    // ---- autolinkdoc: the look -----------------------------------------------------------------------------------

    void look_data()
    {
        QTest::addColumn<QString>("sheet");
        QTest::addColumn<QColor>("linkColor"); // invalid: the palette as it is
        QTest::addColumn<QString>("open");
        QTest::addColumn<QString>("close");
        const QString light = QString::fromLatin1(kLightSheet);
        const QString dark  = darkpalette::chatSheet(darkpalette::tokens());
        const QString plain;
        const struct {
            const char* name;
            QString     sheet;
            QColor      link;
        } sheets[] = {{"light", light, QColor()},
                      {"dark", dark, QColor()},
                      {"no underline", light + QStringLiteral("a { text-decoration: none; color: #00aa00; }\n"), QColor()},
                      {"bold link", light + QStringLiteral("a { font-weight: bold; }\n"), QColor()},
                      {"palette #1cb0f4", light, QColor(0x1c, 0xb0, 0xf4)},
                      {"no sheet", plain, QColor()}};
        const struct {
            const char* name;
            const char* open;
            const char* close;
        } spans[] = {{"text", "", ""},
                     {"bold", "<b>", "</b>"},
                     {"colour", "<span style=\" color:#ff0000;\">", "</span>"},
                     {"italic", "<i>", "</i>"},
                     {"underline", "<u>", "</u>"}};
        for (const auto& sh : sheets) {
            for (const auto& sp : spans)
                QTest::newRow(qPrintable(QStringLiteral("%1, %2").arg(QString::fromLatin1(sh.name), QString::fromLatin1(sp.name)))) << sh.sheet << sh.link << a(sp.open) << a(sp.close);
        }
    }
    void look()
    {
        QFETCH(QString, sheet);
        QFETCH(QColor, linkColor);
        QFETCH(QString, open);
        QFETCH(QString, close);
        QScopedPointer<LinkColor> palette(linkColor.isValid() ? new LinkColor(linkColor) : nullptr);
        QTextDocument doc;
        setup(doc);
        doc.setDefaultStyleSheet(sheet);
        message(&doc, tschat::lightSkin(), QStringLiteral("look ") + open + tsLink(QStringLiteral("https://www.example.org")) + close + QStringLiteral(" and ") + open
                                               + QStringLiteral("shopname.com") + close + QStringLiteral(" now"));
        const QString text = doc.toPlainText();
        QCOMPARE(linkAll(&doc), 1);
        QCOMPARE(doc.toPlainText(), text); // the text never changes
        const QTextCharFormat theirs = formatAt(&doc, findText(&doc, QStringLiteral("www.example.org")) + 2);
        const QTextCharFormat ours   = formatAt(&doc, findText(&doc, QStringLiteral("shopname.com")) + 2);
        QVERIFY(theirs.isAnchor() && !autolinkdoc::isAutoLink(theirs));
        QVERIFY(ours.isAnchor() && autolinkdoc::isAutoLink(ours));
        QCOMPARE(ours.anchorHref(), QStringLiteral("https://shopname.com"));
        QVERIFY2(lookProperties(ours) == lookProperties(theirs), qPrintable(QStringLiteral("ours   %1\ntheirs %2").arg(describe(lookProperties(ours)), describe(lookProperties(theirs)))));
        // The whole address is one link of ours (no piece left out), and its way back is the text's format.
        QCOMPARE(ourLinks(&doc), QStringList{QStringLiteral("shopname.com -> https://shopname.com")});
        const QTextCharFormat plain = formatAt(&doc, findText(&doc, QStringLiteral(" now")) + 1);
        QCOMPARE(autolinkdoc::teamSpeakFormat(ours).fontWeight(), open == QLatin1String("<b>") ? int(QFont::Bold) : plain.fontWeight());
        QVERIFY(!autolinkdoc::teamSpeakFormat(ours).isAnchor());
    }

    // ---- autolinkdoc: where ----------------------------------------------------------------------------------------

    void whereMessagesOnly()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        tschat::fillServerTab(&doc, s);
        tschat::append(&doc, tschat::statusHtml(s, QStringLiteral("21:40:46"), QStringLiteral("Trying to connect to server on example.com")));
        tschat::append(&doc, tschat::statusHtml(s, QStringLiteral("21:40:46"), QStringLiteral("Welcome to TeamSpeak, check teamspeak.com for latest information"),
                                                QStringLiteral("#0aa537"), true));
        tschat::append(&doc, tschat::systemHtml(s, QStringLiteral("21:41:00"), QStringLiteral("You are now talking in channel: ") + tschat::channelHtml(s, QStringLiteral("example.com"))));
        tschat::append(&doc, tschat::dayHtml(s, QStringLiteral("9/28/2026 example.org")));
        tschat::append(&doc, tschat::historyHtml(s, QStringLiteral("2026-10-10 04:44:02 example.net")));
        tschat::append(&doc, tschat::printHtml(s, QStringLiteral("Update 2.7.5 is ready: see example.com/releases")));
        tschat::append(&doc, tschat::printLinkHtml(s, QStringLiteral("details at example.net"), QStringLiteral("https://example.com/x"), QStringLiteral("here")));
        // A nickname that looks like an address, a message without one, and one with one.
        message(&doc, s, QStringLiteral("hello there"), kBob, QStringLiteral("web.example.com"));
        message(&doc, s, QStringLiteral("go to shop.example.org please"), kBob, QStringLiteral("web.example.com"));
        QCOMPARE(linkAll(&doc), 1);
        QCOMPARE(ourLinks(&doc), QStringList{QStringLiteral("shop.example.org -> https://shop.example.org")});
        // A second pass changes nothing.
        const QStringList before = snapshot(&doc);
        QCOMPARE(linkAll(&doc), 0);
        QCOMPARE(snapshot(&doc), before);
    }

    void whereQuoteLines()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        const QString quote = QStringLiteral("<i>") + replies::arrow() + QStringLiteral(" <a href=\"client://17/%1~Alice\">Alice</a>: “visit example.com”</i>").arg(kAlice);
        message(&doc, s, quote + QStringLiteral("<br>my reply: example.org"), kBob, QStringLiteral("Bob"));
        const replydoc::Message before = replydoc::parseBlock(doc.firstBlock());
        QVERIFY(before.hasQuote);
        QCOMPARE(linkAll(&doc), 1);
        QCOMPARE(ourLinks(&doc), QStringList{QStringLiteral("example.org -> https://example.org")});
        const replydoc::Message after = replydoc::parseBlock(doc.firstBlock());
        QVERIFY(after.hasQuote);
        QCOMPARE(after.quote.snippet, before.quote.snippet);
        QCOMPARE(after.textStart, before.textStart);
        QCOMPARE(after.text, before.text);
        // As a reply line (ChatReplies' picture): the body is linked the same.
        autolinkdoc::giveBack(&doc);
        QVERIFY(replydoc::collapse(&doc, replydoc::parseBlock(doc.firstBlock()), replydoc::objectPrefix() + QStringLiteral("t.1"), QSizeF(200, 16)));
        QCOMPARE(linkAll(&doc), 1);
        QCOMPARE(ourLinks(&doc), QStringList{QStringLiteral("example.org -> https://example.org")});
        QVERIFY(replydoc::parseBlock(doc.firstBlock()).hasQuote);
        QVERIFY(replydoc::restoreAll(&doc) > 0);
        QVERIFY(replydoc::parseBlock(doc.firstBlock()).hasQuote);
    }

    void whereSpoilers()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        message(&doc, s, QStringLiteral("[spoiler]example.com/secret[/spoiler] and example.org"));
        message(&doc, s, QStringLiteral("[SPOILER]a example.net[/Spoiler]"));
        message(&doc, s, QStringLiteral("[spoiler]never closed example.net"));
        message(&doc, s, QStringLiteral("[spoiler]x[/spoiler]shopname.com[spoiler]y[/spoiler]"));
        // Raw pairs: never inside one (an anchor there would keep the pair from hiding).
        QCOMPARE(linkAll(&doc), 3);
        QCOMPARE(ourLinks(&doc), (QStringList{QStringLiteral("example.org -> https://example.org"), QStringLiteral("example.net -> https://example.net"),
                                              QStringLiteral("shopname.com -> https://shopname.com")}));
        int rawPairs = 0;
        for (QTextBlock b = doc.begin(); b.isValid(); b = b.next())
            rawPairs += textspoilerdoc::rawPairs(b, replydoc::parseBlock(b).textStart).size();
        QCOMPARE(rawPairs, 4); // every pair is still a raw pair the spoilers' pass hides
        // Hidden: nothing of ours inside.
        int serial = 0;
        for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
            const QVector<textspoilerdoc::Pair> pairs = textspoilerdoc::rawPairs(b, replydoc::parseBlock(b).textStart);
            QVector<QString>                    keys;
            QVector<bool>                       open;
            for (int i = 0; i < pairs.size(); ++i) {
                keys << QStringLiteral("k%1:%2").arg(b.blockNumber()).arg(i);
                open << false;
            }
            textspoilerdoc::hide(&doc, pairs, keys, open, &serial);
        }
        QCOMPARE(textspoilerdoc::spoilersIn(&doc).size(), 4);
        QCOMPARE(linkAll(&doc), 0);
        QVERIFY(!doc.toPlainText().contains(QLatin1String("secret")));
        // Revealed: linked like any text, the tint kept.
        const textspoilerdoc::Spoiler first = textspoilerdoc::spoilersIn(&doc).first();
        QVERIFY(textspoilerdoc::reveal(&doc, first));
        QCOMPARE(linkAll(&doc), 1);
        const int             at = findText(&doc, QStringLiteral("example.com/secret"));
        const QTextCharFormat f  = formatAt(&doc, at + 3);
        QVERIFY(autolinkdoc::isAutoLink(f));
        QCOMPARE(f.anchorHref(), QStringLiteral("https://example.com/secret"));
        QCOMPARE(textspoilerdoc::kindOf(f), int(textspoilerdoc::Revealed));
        QVERIFY(f.background().style() != Qt::NoBrush); // the tint
        // Hidden again: our anchor goes with the spoiler's way back; the pair hides again.
        QVERIFY(textspoilerdoc::unhide(&doc, textspoilerdoc::spoilersIn(&doc).first()));
        QVERIFY(!autolinkdoc::isAutoLink(formatAt(&doc, findText(&doc, QStringLiteral("example.com/secret")) + 3)));
        const QTextBlock b0 = doc.firstBlock();
        const QVector<textspoilerdoc::Pair> again = textspoilerdoc::rawPairs(b0, replydoc::parseBlock(b0).textStart);
        QCOMPARE(again.size(), 1);
        QCOMPARE(textspoilerdoc::hide(&doc, again, {QStringLiteral("k0:0")}, {false}, &serial), 1);
        QVERIFY(!doc.toPlainText().contains(QLatin1String("secret")));
        // Everything given back: TeamSpeak's text exactly.
        textspoilerdoc::restoreAll(&doc);
        autolinkdoc::giveBack(&doc);
        QTextDocument control;
        setup(control);
        message(&control, s, QStringLiteral("[spoiler]example.com/secret[/spoiler] and example.org"));
        message(&control, s, QStringLiteral("[SPOILER]a example.net[/Spoiler]"));
        message(&control, s, QStringLiteral("[spoiler]never closed example.net"));
        message(&control, s, QStringLiteral("[spoiler]x[/spoiler]shopname.com[spoiler]y[/spoiler]"));
        QCOMPARE(snapshot(&doc), snapshot(&control));
    }

    void wherePollsAndMedia()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        polls::Poll poll;
        poll.key       = QStringLiteral("3f9a1c2e5b6d7e80");
        poll.question  = QStringLiteral("Vote at vote.example.org?");
        poll.channelId = 12;
        poll.options << QStringLiteral("shop.example.com") << QStringLiteral("no");
        QString body = QStringLiteral("\U0001F4CA Poll: ") + tschat::escaped(poll.question);
        for (int i = 0; i < poll.options.size(); ++i)
            body += QStringLiteral("<br>%1. %2").arg(i + 1).arg(tschat::escaped(poll.options.at(i)));
        body += QStringLiteral("<br>") + tschat::linkHtml(s, QStringLiteral("https://github.com/Metihttp/Teamspeak_Media_chat#") + polls::markerFragment(poll), QStringLiteral("Vote with TS Media chat"));
        message(&doc, s, body);
        // A media message: the caption is linked, the note after the file link is not.
        const QString file = QStringLiteral("ts3file://127.0.0.1?port=9987&channel=1&path=%2F&name=a.png&size=1");
        message(&doc, s, QStringLiteral("caption shopname.com ") + tschat::linkHtml(s, file, QStringLiteral("a.png")) + QStringLiteral(" <i>see example.net for TS Media chat</i>"));
        const polldoc::Found before = polldoc::parseBlock(doc.firstBlock());
        QVERIFY(before.block >= 0 && !before.collapsed);
        QCOMPARE(linkAll(&doc), 1);
        QCOMPARE(ourLinks(&doc), QStringList{QStringLiteral("shopname.com -> https://shopname.com")});
        const polldoc::Found after = polldoc::parseBlock(doc.firstBlock());
        QCOMPARE(after.block, before.block);
        QCOMPARE(after.from, before.from);
        QCOMPARE(after.to, before.to);
        QCOMPARE(replydoc::parseBlock(doc.lastBlock()).mediaLabel, QStringLiteral("a.png"));
    }

    void whereNextToTeamSpeakAndEmoji()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        message(&doc, s, tsLink(QStringLiteral("https://www.example.com")) + QStringLiteral(" example.org ") + tsLink(QStringLiteral("http://example.net/a")) + QStringLiteral("/b"));
        message(&doc, s, QStringLiteral("\U0001F600shopname.com\U0001F600 and :) x.com"));
        ChatEmoji::processDocument(&doc, 1.0);
        int hd = 0;
        for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
            for (auto it = b.begin(); !it.atEnd(); ++it)
                hd += emojiformat::isHd(it.fragment().charFormat()) ? 1 : 0;
        }
        QVERIFY(hd >= 2);
        QCOMPARE(linkAll(&doc), 3);
        QCOMPARE(ourLinks(&doc), (QStringList{QStringLiteral("example.org -> https://example.org"), QStringLiteral("shopname.com -> https://shopname.com"),
                                              QStringLiteral("x.com -> https://x.com")}));
        // TeamSpeak's links untouched.
        const QTextCharFormat ts = formatAt(&doc, findText(&doc, QStringLiteral("https://www.example.com")) + 1);
        QVERIFY(ts.isAnchor() && !autolinkdoc::isAutoLink(ts));
        QCOMPARE(ts.anchorHref(), QStringLiteral("https://www.example.com"));
        QVERIFY(!autolinkdoc::isAutoLink(formatAt(&doc, findText(&doc, QStringLiteral("/b")))));
        // The HD emoji are still HD emoji, and ChatEmoji leaves the links alone on another pass.
        ChatEmoji::processDocument(&doc, 1.0);
        QCOMPARE(ourLinks(&doc).size(), 3);
    }

    void whereMentionPill()
    {
        QTextDocument doc;
        setup(doc);
        message(&doc, tschat::darkSkin(), QStringLiteral("hi shop.example.com and example.org"), kBob, QStringLiteral("Bob"));
        layoutdoc::Env env = envFor(layoutart::Mode::Cozy, true);
        env.mentions       = true;
        env.ownNick        = QStringLiteral("shop.example.com");
        env.ownUid         = kAlice;
        QVERIFY(layoutdoc::styleAll(&doc, env) > 0);
        QVERIFY(formatAt(&doc, findText(&doc, QStringLiteral("shop.example.com")) + 2).hasProperty(layoutformat::kApplied)); // the pill
        QCOMPARE(linkAll(&doc), 1);
        QCOMPARE(ourLinks(&doc), QStringList{QStringLiteral("example.org -> https://example.org")});
        // The layout styled it already: the module asks it to look again (module test); its way back keeps ours.
        QVERIFY(layoutdoc::restoreAll(&doc) > 0);
        QCOMPARE(ourLinks(&doc), QStringList{QStringLiteral("example.org -> https://example.org")});
    }

    // ---- autolinkdoc: every reader reads the message as before ----------------------------------------------------

    void readers()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        message(&doc, s, QStringLiteral("look at shopname.com and ") + tsLink(QStringLiteral("https://www.example.com/watch?v=1")) + QStringLiteral(" then example.org/a.png"));
        message(&doc, s, QStringLiteral("<i>") + replies::arrow() + QStringLiteral(" <a href=\"client://17/%1~Alice\">Alice</a>: “look at shopname.com”</i><br>sure, example.net").arg(kAlice), kBob, QStringLiteral("Bob"));
        message(&doc, s, QStringLiteral("سایت shopname.ir رو ببین [spoiler]example.com[/spoiler] \U0001F600"));
        message(&doc, s, tsLink(QStringLiteral("https://example.org/first")) + QStringLiteral(" shop.example.net ") + tsLink(QStringLiteral("https://example.com/second")));
        ChatEmoji::processDocument(&doc, 1.0);
        struct Read {
            QString     text, nick, quote, key, copy;
            int         textStart = 0;
            bool        hasQuote  = false;
        };
        const auto readAll = [&doc] {
            QVector<Read> out;
            for (QTextBlock b = doc.begin(); b.isValid(); b = b.next()) {
                const replydoc::Message m = replydoc::parseBlock(b);
                Read                    r;
                r.text      = m.text;
                r.nick      = m.nick;
                r.quote     = m.quote.snippet;
                r.hasQuote  = m.hasQuote;
                r.textStart = m.textStart;
                r.key       = textreactdoc::identify(b).hash;
                r.copy      = ChatEmoji::originalText(&doc, b.position(), b.position() + b.length() - 1);
                out << r;
            }
            return out;
        };
        const auto previewLinks = [&doc] {
            QStringList out;
            for (const linkdoc::Link& l : linkdoc::findLinks(&doc))
                out << QStringLiteral("%1 %2-%3 %4 #%5").arg(l.block).arg(l.start).arg(l.end).arg(l.href).arg(l.index);
            return out;
        };
        const QVector<Read> before   = readAll();
        const QStringList   previews = previewLinks();
        const QString       plain    = doc.toPlainText();
        QCOMPARE(previews.size(), 3);
        QCOMPARE(linkAll(&doc), 5);
        const QVector<Read> after = readAll();
        for (int i = 0; i < before.size(); ++i) {
            QCOMPARE(after.at(i).text, before.at(i).text);
            QCOMPARE(after.at(i).nick, before.at(i).nick);
            QCOMPARE(after.at(i).quote, before.at(i).quote);
            QCOMPARE(after.at(i).hasQuote, before.at(i).hasQuote);
            QCOMPARE(after.at(i).textStart, before.at(i).textStart);
            QCOMPARE(after.at(i).key, before.at(i).key);
            QCOMPARE(after.at(i).copy, before.at(i).copy);
        }
        QCOMPARE(doc.toPlainText(), plain);
        // Link previews: ours are no links to them (no slot, no load, no request); TeamSpeak's keep their places.
        QCOMPARE(previewLinks(), previews);
    }

    // An address whose href would hold "ts3file" (the readers of TS Media's media links look for it in an anchor's href) is
    // never linked (review): the message reads as before for reply quotes, reaction keys and the media readers (no file
    // request, no note after a "media link" removed); apply() refuses one too.
    void readersTs3fileWords()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        const QString words   = QStringLiteral("the tool is at github.com/someone/ts3file-browser and it works");
        const QString crafted = QStringLiteral("look example.com/ts3filex?serverUID=abc123&channel=1&filename=cat.png&port=9987&tsm=2 secret words after it");
        message(&doc, s, tschat::escaped(words));
        message(&doc, s, tschat::escaped(crafted));
        const QStringList before = snapshot(&doc);
        const QString     key    = textreactdoc::identify(doc.firstBlock()).hash;
        QCOMPARE(replydoc::parseBlock(doc.firstBlock()).text, words);
        QCOMPARE(linkAll(&doc), 0);
        QCOMPARE(snapshot(&doc), before);
        const replydoc::Message first = replydoc::parseBlock(doc.firstBlock());
        QCOMPARE(first.text, words);
        QVERIFY(first.mediaLabel.isEmpty());
        QCOMPARE(replydoc::parseBlock(doc.lastBlock()).text, crafted);
        QCOMPARE(textreactdoc::identify(doc.firstBlock()).hash, key);
        // apply() never makes one either (a link handed to it by mistake).
        const int at = findText(&doc, QStringLiteral("github.com/someone/ts3file-browser"));
        const QVector<autolinkdoc::Link> forged = {{0, at, at + int(qstrlen("github.com/someone/ts3file-browser")), QStringLiteral("https://github.com/someone/ts3file-browser")}};
        QCOMPARE(autolinkdoc::apply(&doc, forged, autolinkdoc::lookFor(&doc)), 0);
        QCOMPARE(autolinkdoc::count(&doc), 0);
    }

    // Readers of anchors take ours for text even where we never link (defence in depth): a poll marker, a quote line.
    void readersIgnoreOurs()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        message(&doc, s, QStringLiteral("vote at example.org/p#tsmpoll1-3f9a1c2e5b6d7e80-3s-12"));
        message(&doc, s, QStringLiteral("<i>") + replies::arrow() + QStringLiteral(" <a href=\"client://17/%1~Alice\">Alice</a>: “look example.com”</i><br>ok").arg(kAlice), kBob, QStringLiteral("Bob"));
        QCOMPARE(linkAll(&doc), 0); // "#tsm" is never linked, a quote line never
        // Forged anchors of ours there (as if a later rule linked them).
        const autolinkdoc::Look look = autolinkdoc::lookFor(&doc);
        const int  p = findText(&doc, QStringLiteral("example.org/p#tsmpoll1"));
        const int  q = findText(&doc, QStringLiteral("example.com"));
        const QVector<autolinkdoc::Link> forged = {{0, p, p + int(qstrlen("example.org/p#tsmpoll1-3f9a1c2e5b6d7e80-3s-12")), QStringLiteral("https://example.org/p#tsmpoll1-3f9a1c2e5b6d7e80-3s-12")},
                                                   {1, q, q + 11, QStringLiteral("https://example.com")}};
        QCOMPARE(autolinkdoc::apply(&doc, forged, look), 2);
        QCOMPARE(autolinkdoc::count(&doc), 2);
        QCOMPARE(polldoc::parseBlock(doc.firstBlock()).block, -1); // no poll marker of ours
        const replydoc::Message m = replydoc::parseBlock(doc.lastBlock());
        QVERIFY(m.hasQuote); // the quote line is still one (ours is no foreign link)
        QCOMPARE(m.quote.snippet, QStringLiteral("look example.com"));
        // Runs a module keeps are TeamSpeak's (no anchor of ours to give back after we left).
        const QTextCharFormat ours = formatAt(&doc, q + 2);
        QVERIFY(autolinkdoc::isAutoLink(ours));
        const QPair<QString, QTextFormat> run = replydoc::receivedRun(QStringLiteral("example.com"), ours);
        QVERIFY(!autolinkdoc::isAutoLink(run.second));
        QVERIFY(!run.second.toCharFormat().isAnchor());
        QVERIFY(linkdoc::findLinks(&doc).isEmpty());
    }

    // A module that keeps TeamSpeak's runs keeps them without our anchor (a poll card's text: forged, raw polls are never
    // linked), so giving them back after our unload brings none back.
    void keptRunsAreTeamSpeaks()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      doc;
        setup(doc);
        polls::Poll poll;
        poll.key       = QStringLiteral("3f9a1c2e5b6d7e80");
        poll.question  = QStringLiteral("Meet at vote.example.org?");
        poll.channelId = 12;
        poll.options << QStringLiteral("yes") << QStringLiteral("no");
        QString body = QStringLiteral("\U0001F4CA Poll: ") + tschat::escaped(poll.question);
        for (int i = 0; i < poll.options.size(); ++i)
            body += QStringLiteral("<br>%1. %2").arg(i + 1).arg(tschat::escaped(poll.options.at(i)));
        body += QStringLiteral("<br>") + tschat::linkHtml(s, QStringLiteral("https://github.com/Metihttp/Teamspeak_Media_chat#") + polls::markerFragment(poll), QStringLiteral("Vote with TS Media chat"));
        message(&doc, s, body);
        const QStringList before = snapshot(&doc);
        const int         at     = findText(&doc, QStringLiteral("vote.example.org"));
        QCOMPARE(autolinkdoc::apply(&doc, {{0, at, at + 16, QStringLiteral("https://vote.example.org")}}, autolinkdoc::lookFor(&doc)), 1);
        const QVector<polldoc::Found> found = polldoc::scan(&doc);
        QCOMPARE(found.size(), 1);
        QVERIFY(polldoc::collapse(&doc, found.first(), polldoc::objectPrefix() + QStringLiteral("t1"), QSizeF(300, 200)));
        QCOMPARE(autolinkdoc::count(&doc), 0);
        QVERIFY(polldoc::restoreAll(&doc) > 0);
        QCOMPARE(autolinkdoc::count(&doc), 0); // TeamSpeak's text came back, not our anchor
        QCOMPARE(snapshot(&doc), before);
    }

    // A reply to a message with a linked address quotes exactly what 2.7.4 quoted (the quote is made of its text).
    void replyQuotesTheSameText()
    {
        const tschat::Skin s = tschat::darkSkin();
        QTextDocument      plain;
        QTextDocument      linked;
        for (QTextDocument* doc : {&plain, &linked}) {
            setup(*doc);
            message(doc, s, QStringLiteral("cheap at shopname.com, see example.org/deals?x=1 and ") + tsLink(QStringLiteral("https://www.example.com")));
        }
        QCOMPARE(linkAll(&linked), 2);
        const auto reply = [](QTextDocument* doc) {
            const replydoc::Message m = replydoc::parseBlock(doc->firstBlock());
            replies::Original       o;
            o.nick     = m.nick;
            o.uid      = m.uid;
            o.clientId = m.clientId;
            o.minutes  = m.minutes;
            o.text     = m.text;
            return replies::composeReply(o, QStringLiteral("agreed"), 8192);
        };
        QCOMPARE(reply(&linked), reply(&plain));
        QVERIFY(reply(&linked).contains(QLatin1String("shopname.com"))); // as text: no [URL] added
        QVERIFY(!reply(&linked).contains(QLatin1String("[URL]shopname")));
    }

    // TS Media's layout (Cozy) styles our links as body links like TeamSpeak's: the same colour and underline colour; its
    // hover underline finds them (a body link: not a client or file link).
    void layoutStylesOursLikeTeamSpeaks()
    {
        QTextDocument doc;
        setup(doc);
        message(&doc, tschat::darkSkin(), tsLink(QStringLiteral("https://www.example.org")) + QStringLiteral(" and shopname.com"));
        QCOMPARE(linkAll(&doc), 1);
        QVERIFY(layoutdoc::styleAll(&doc, envFor(layoutart::Mode::Cozy, true)) > 0);
        const QTextCharFormat theirs = formatAt(&doc, findText(&doc, QStringLiteral("www.example.org")) + 1);
        const QTextCharFormat ours   = formatAt(&doc, findText(&doc, QStringLiteral("shopname.com")) + 1);
        QVERIFY(theirs.hasProperty(layoutformat::kApplied));
        QVERIFY(ours.hasProperty(layoutformat::kApplied));
        QCOMPARE(ours.foreground().color(), theirs.foreground().color());
        QCOMPARE(ours.underlineColor(), theirs.underlineColor());
        QVERIFY(autolinkdoc::isAutoLink(ours));
        QVERIFY(layoutdoc::restoreAll(&doc) > 0);
        QVERIFY(autolinkdoc::isAutoLink(formatAt(&doc, findText(&doc, QStringLiteral("shopname.com")) + 1)));
        QVERIFY(!formatAt(&doc, findText(&doc, QStringLiteral("shopname.com")) + 1).hasProperty(layoutformat::kApplied));
    }

    // ---- autolinkdoc: dark mode, the layout, spoilers and emoji, and the way back -----------------------------------

    void darkMode()
    {
        const DarkMaps maps = darkMaps();
        QTextDocument  doc;
        setup(doc);
        doc.setDefaultStyleSheet(QString::fromLatin1(kLightSheet));
        message(&doc, tschat::lightSkin(), tsLink(QStringLiteral("https://www.example.org")) + QStringLiteral(" and shopname.com"));
        QCOMPARE(linkAll(&doc), 1);
        const int  theirs = findText(&doc, QStringLiteral("www.example.org")) + 1;
        const int  ours   = findText(&doc, QStringLiteral("shopname.com")) + 1;
        const auto color  = [&doc](int p) { return formatAt(&doc, p).foreground().color(); };
        QCOMPARE(color(ours), color(theirs));
        const QColor light = color(theirs);
        darkchat::recolor(&doc, maps.forward, true);
        QVERIFY(color(theirs) != light);
        QCOMPARE(color(ours), color(theirs)); // recoloured like TeamSpeak's link
        // A link made while dark: dark mode's look, no way back of the text's colour on it.
        doc.setDefaultStyleSheet(darkpalette::chatSheet(darkpalette::tokens()));
        message(&doc, tschat::lightSkin(), tsLink(QStringLiteral("https://www.example.net")) + QStringLiteral(" and example.com"));
        QCOMPARE(linkAll(&doc), 1);
        const int theirs2 = findText(&doc, QStringLiteral("www.example.net")) + 1;
        const int ours2   = findText(&doc, QStringLiteral("example.com")) + 1;
        QCOMPARE(color(ours2), color(theirs2));
        QVERIFY(!formatAt(&doc, ours2).hasProperty(darkchat::kOriginal));
        darkchat::recolor(&doc, maps.back, false);
        doc.setDefaultStyleSheet(QString::fromLatin1(kLightSheet));
        QCOMPARE(color(ours), light);
        QCOMPARE(color(theirs), light);
        QCOMPARE(color(ours2), color(theirs2));
        QCOMPARE(darkchat::taggedCount(&doc), 0);
    }

    void roundtrip_data()
    {
        QTest::addColumn<QString>("ops"); // D dark on, d dark off, L layout Cozy, l layout given back, R reveal, E emoji, N link (the module's pass)
        QTest::newRow("dark, layout, reveal, emoji, off") << QStringLiteral("NDNLNRNENdNlN");
        QTest::newRow("layout first") << QStringLiteral("LNDNRNlNdN");
        QTest::newRow("linked while dark") << QStringLiteral("DNRNENLNdNlN");
        QTest::newRow("reveal before link") << QStringLiteral("RNDNdN");
        QTest::newRow("given back while styled and dark") << QStringLiteral("NLNDN");
    }
    void roundtrip()
    {
        QFETCH(QString, ops);
        const DarkMaps maps   = darkMaps();
        const QString  light  = QString::fromLatin1(kLightSheet);
        const QString  dark   = darkpalette::chatSheet(darkpalette::tokens());
        const auto     fill   = [&light](QTextBrowser* view) {
            QTextDocument* doc = view->document();
            setup(*doc);
            doc->setDefaultStyleSheet(light);
            const tschat::Skin s = tschat::lightSkin();
            tschat::append(doc, tschat::systemHtml(s, QStringLiteral("15:56:16"), QStringLiteral("You are now talking in channel: ") + tschat::channelHtml(s, QStringLiteral("Home"))));
            message(doc, s, QStringLiteral("look at <b>shopname.com</b> and ") + tsLink(QStringLiteral("https://www.example.com")) + QStringLiteral(" \U0001F600 example.org/a?b=1"));
            message(doc, s, QStringLiteral("[spoiler]secret example.net/x[/spoiler] then <span style=\" color:#ff0000;\">red.example.com</span>"), kBob, QStringLiteral("Bob"));
            message(doc, s, QStringLiteral("<i>") + replies::arrow() + QStringLiteral(" <a href=\"client://17/%1~Alice\">Alice</a>: “look at shopname.com”</i><br>ok example.com").arg(kAlice), kBob, QStringLiteral("Bob"));
            message(doc, s, QStringLiteral("ends with a link example.net"));
            int serial = 0;
            for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                const replydoc::Message m = replydoc::parseBlock(b);
                if (m.block < 0)
                    continue;
                const QVector<textspoilerdoc::Pair> pairs = textspoilerdoc::rawPairs(b, m.textStart);
                QVector<QString>                    keys;
                QVector<bool>                       open;
                for (int i = 0; i < pairs.size(); ++i) {
                    keys << QStringLiteral("k%1").arg(i);
                    open << false;
                }
                textspoilerdoc::hide(doc, pairs, keys, open, &serial);
            }
        };
        QTextBrowser control;
        QTextBrowser linked;
        for (QTextBrowser* view : {&control, &linked}) {
            view->setOpenLinks(false);
            view->resize(600, 400);
            fill(view);
        }
        bool styled = false;
        for (const QChar op : ops) {
            for (QTextBrowser* view : {&control, &linked}) {
                QTextDocument* doc = view->document();
                switch (op.unicode()) {
                case 'D':
                    darkchat::recolor(doc, maps.forward, true);
                    doc->setDefaultStyleSheet(dark);
                    break;
                case 'd':
                    darkchat::recolor(doc, maps.back, false);
                    doc->setDefaultStyleSheet(light);
                    break;
                case 'L':
                    layoutdoc::styleAll(doc, envFor(layoutart::Mode::Cozy, false));
                    styled = true;
                    break;
                case 'l':
                    layoutdoc::restoreAll(doc);
                    styled = false;
                    break;
                case 'R':
                    for (const textspoilerdoc::Spoiler& sp : textspoilerdoc::spoilersIn(doc))
                        textspoilerdoc::reveal(doc, sp);
                    break;
                case 'E':
                    ChatEmoji::processDocument(doc, 1.0);
                    break;
                case 'N':
                    if (view == &linked)
                        linkAll(doc);
                    break;
                default:
                    break;
                }
            }
        }
        QVERIFY(autolinkdoc::count(linked.document()) > 0);
        // E9: a click on the last link, then TeamSpeak's next line (QTextEdit::append copies the view's format).
        for (QTextBrowser* view : {&control, &linked}) {
            QTextCursor c(view->document());
            c.setPosition(findText(view->document(), QStringLiteral("example.net")) + 3);
            view->setTextCursor(c);
            view->append(QStringLiteral("<span style=\"color:#33597d\">*** someone left</span>"));
        }
        // The way back (the layout first, as at unload).
        if (styled) {
            layoutdoc::restoreAll(control.document());
            layoutdoc::restoreAll(linked.document());
        }
        QVERIFY(autolinkdoc::giveBack(linked.document(), &linked) > 0);
        QCOMPARE(autolinkdoc::count(linked.document()), 0);
        const QStringList want = snapshot(control.document());
        const QStringList got  = snapshot(linked.document());
        QVERIFY2(got == want, qPrintable(diff(want, got).join(QLatin1Char('\n'))));
        QCOMPARE(linked.currentCharFormat(), control.currentCharFormat());
        QCOMPARE(linked.document()->toPlainText(), control.document()->toPlainText());
    }

    // ---- the click path (TeamSpeak's: the anchor under the pointer, then QDesktopServices::openUrl) ----------------

    void clickpath()
    {
        Chat chat(600, 300);
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("look shop.example.com please, bücher.example.com and example.com/فروش?q=1"));
        chat.settle();
        QCOMPARE(linkAll(chat.doc()), 3);
        chat.settle();
        QStringList clicked;
        connect(&chat.browser, &QTextBrowser::anchorClicked, this, [&clicked](const QUrl& url) { clicked << url.toString(QUrl::FullyEncoded); });
        QDesktopServices::setUrlHandler(QStringLiteral("https"), this, "openedUrl");
        QDesktopServices::setUrlHandler(QStringLiteral("http"), this, "openedUrl");
        m_opened.clear();
        const struct {
            const char* text;
            const char* href;
            const char* opened;
        } cases[] = {{"shop.example.com", "https://shop.example.com", "https://shop.example.com"},
                     {"bücher.example.com", "https://xn--bcher-kva.example.com", "https://xn--bcher-kva.example.com"},
                     {"example.com/فروش?q=1", "https://example.com/فروش?q=1", "https://example.com/%D9%81%D8%B1%D9%88%D8%B4?q=1"}};
        QWidget* vp = chat.browser.viewport();
        for (const auto& c : cases) {
            const int   at = findText(chat.doc(), a(c.text)) + 2;
            QTextCursor cursor(chat.doc());
            cursor.setPosition(at);
            const QPoint p = chat.browser.cursorRect(cursor).center();
            QCOMPARE(chat.browser.anchorAt(p), a(c.href));
            QMouseEvent move(QEvent::MouseMove, p, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(vp, &move);
            QCOMPARE(vp->cursor().shape(), Qt::PointingHandCursor);
            clicked.clear();
            QMouseEvent press(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, p, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(vp, &press);
            QApplication::sendEvent(vp, &release);
            QCOMPARE(clicked.size(), 1); // one left click: one activation
            // TeamSpeak's handler: the anchor under the pointer -> QUrl -> QDesktopServices::openUrl(QUrl::fromEncoded(...)).
            const QUrl url = QUrl::fromEncoded(QUrl(chat.browser.anchorAt(p)).toString().toUtf8());
            QVERIFY(url.isValid());
            QCOMPARE(url.scheme(), QStringLiteral("https"));
            QVERIFY(url.host().endsWith(QLatin1String("example.com"))); // never anything but a reserved test name here
            m_opened.clear();
            QVERIFY(QDesktopServices::openUrl(url));
            QCOMPARE(m_opened, QStringList{a(c.opened)});
        }
        // A drag that starts on a link selects and opens nothing.
        clicked.clear();
        const int   at = findText(chat.doc(), QStringLiteral("shop.example.com")) + 1;
        QTextCursor cursor(chat.doc());
        cursor.setPosition(at);
        const QPoint p = chat.browser.cursorRect(cursor).center();
        QMouseEvent  press(QEvent::MouseButtonPress, p, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent  drag(QEvent::MouseMove, p + QPoint(60, 0), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent  release(QEvent::MouseButtonRelease, p + QPoint(60, 0), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(vp, &press);
        QApplication::sendEvent(vp, &drag);
        QApplication::sendEvent(vp, &release);
        QCOMPARE(clicked.size(), 0);
        const QString selected = chat.browser.textCursor().selectedText();
        QVERIFY2(selected.startsWith(QLatin1String("hop.")), qPrintable(selected));
    }

    // ---- the reader's place -------------------------------------------------------------------------------------------

    void place_data()
    {
        QTest::addColumn<QString>("extra"); // added to the sheet
        QTest::newRow("TeamSpeak's links") << QString();
        QTest::newRow("a skin with bold links") << QStringLiteral("a { font-weight: bold; font-size: 14pt; }\n");
    }
    void place()
    {
        QFETCH(QString, extra);
        for (const bool end : {true, false}) {
            Chat chat(700, 500);
            chat.doc()->setDefaultStyleSheet(QString::fromLatin1(kLightSheet) + extra);
            fillHistory(chat.doc(), 1500, 4);
            chat.settle();
            QScrollBar* bar = chat.browser.verticalScrollBar();
            bar->setValue(end ? bar->maximum() : bar->maximum() / 2);
            const chatscroll::TextPlace before = chatscroll::captureText(&chat.browser);
            const qreal                 top    = chatscroll::lineTopOf(chat.doc(), before.cursor.position()) - bar->value();
            const int                   syncs  = chatscroll::syncRangeCalls();
            chat.attach();
            QVERIFY(chat.links->hasWork(&chat.browser));
            for (int guard = 0; guard < 1000 && chat.links->hasWork(&chat.browser); ++guard)
                chat.links->runStep();
            QVERIFY(!chat.links->hasWork(&chat.browser));
            if (extra.isEmpty())
                QCOMPARE(chatscroll::syncRangeCalls(), syncs); // no step lays the whole chat out
            QVERIFY(autolinkdoc::count(chat.doc()) > 700);
            chat.settle();
            if (end) {
                QVERIFY2(chatscroll::atBottom(&chat.browser), qPrintable(QStringLiteral("%1/%2").arg(bar->value()).arg(bar->maximum())));
            } else {
                const qreal now = chatscroll::lineTopOf(chat.doc(), before.cursor.position()) - bar->value();
                QVERIFY2(qAbs(now - top) <= 1.0, qPrintable(QStringLiteral("the top line moved by %1 px").arg(now - top)));
            }
        }
    }

    // A chat in a background tab (hidden after it was shown) and scrolled above its end, under a skin whose links have
    // another font: the history linked while it is hidden keeps its place for when it shows again (review).
    void placeHidden()
    {
        Chat chat(700, 500);
        chat.doc()->setDefaultStyleSheet(QString::fromLatin1(kLightSheet) + QStringLiteral("a { font-weight: bold; font-size: 14pt; }\n"));
        fillHistory(chat.doc(), 1500, 4);
        chat.settle();
        QScrollBar* bar = chat.browser.verticalScrollBar();
        bar->setValue(bar->maximum() / 2);
        const chatscroll::TextPlace before = chatscroll::captureText(&chat.browser);
        const qreal                 top    = chatscroll::lineTopOf(chat.doc(), before.cursor.position()) - bar->value();
        chat.browser.hide();
        chat.attach();
        chat.links->runEarly();
        for (int guard = 0; guard < 1000 && chat.links->hasWork(&chat.browser); ++guard)
            chat.links->runStep();
        QVERIFY(!chat.links->hasWork(&chat.browser));
        QVERIFY(autolinkdoc::count(chat.doc()) > 700);
        chat.browser.show();
        chat.settle();
        const qreal now = chatscroll::lineTopOf(chat.doc(), before.cursor.position()) - bar->value();
        QVERIFY2(qAbs(now - top) <= 1.0, qPrintable(QStringLiteral("the top line moved by %1 px").arg(now - top)));
    }

    // ---- ChatAutoLink -------------------------------------------------------------------------------------------------

    void moduleNewLine()
    {
        Chat chat(600, 300);
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("old message with example.org"));
        chat.attach();
        QVERIFY(chat.links->hasWork(&chat.browser));
        QTRY_VERIFY_WITH_TIMEOUT(!chat.links->hasWork(&chat.browser), 3000);
        QCOMPARE(autolinkdoc::count(chat.doc()), 1);
        // The chat layout's model: its document watcher, connected after ours, posts its step (as ChatLayout::watch does).
        bool linkedAtStep = false;
        bool stepRan      = false;
        connect(chat.doc(), &QTextDocument::contentsChange, this, [&](int, int, int added) {
            if (added <= 0 || stepRan)
                return;
            QMetaObject::invokeMethod(this, [&] {
                stepRan      = true;
                linkedAtStep = !autolinkdoc::ours(chat.doc()->lastBlock()).isEmpty();
            }, Qt::QueuedConnection);
        });
        const int early = chat.links->stats().early;
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("new one: shopname.com"));
        QVERIFY(chat.links->earlyPending());
        QTRY_VERIFY_WITH_TIMEOUT(stepRan, 2000);
        QVERIFY(linkedAtStep); // linked before the layout's step (and TeamSpeak's paint) saw the line
        QCOMPARE(chat.links->stats().early, early + 1);
        QCOMPARE(autolinkdoc::count(chat.doc()), 2);
        // Another module editing when the pass comes: nothing then, the step after does it.
        chat.mutating = true;
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("third: example.net"));
        QTest::qWait(30);
        QCOMPARE(autolinkdoc::count(chat.doc()), 2);
        QVERIFY(chat.links->hasWork(&chat.browser));
        chat.mutating = false;
        QTRY_COMPARE_WITH_TIMEOUT(autolinkdoc::count(chat.doc()), 3, 2000);
        QVERIFY(!chat.mutating); // set around our edit, then back
    }

    // At attach, the first step comes on the 0 ms timer: the newest lines are linked before a step the layout queues after
    // its own attach (ChatIntegration attaches us first), so it never has to style them again.
    void moduleFirstStepBeforeLayout()
    {
        Chat chat(600, 300);
        for (int i = 0; i < 30; ++i)
            message(chat.doc(), tschat::darkSkin(), QStringLiteral("line %1 with example.org/p%1").arg(i));
        chat.settle();
        chat.attach();
        QVERIFY(chat.links->earlyPending());
        bool stepRan      = false;
        int  linkedAtStep = 0;
        QMetaObject::invokeMethod(this, [&] {
            stepRan      = true;
            linkedAtStep = autolinkdoc::count(chat.doc());
        }, Qt::QueuedConnection);
        QTRY_VERIFY_WITH_TIMEOUT(stepRan, 2000);
        QCOMPARE(linkedAtStep, 30);
    }

    void moduleLayoutFirst()
    {
        Chat chat(600, 300);
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("hello example.org"));
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("plain words"));
        layoutdoc::styleAll(chat.doc(), envFor(layoutart::Mode::Cozy, true));
        QVERIFY(layoutformat::leadOf(chat.doc()->firstBlock()).styled);
        chat.attach();
        chat.links->processNow();
        QCOMPARE(autolinkdoc::count(chat.doc()), 1);
        QCOMPARE(chat.restyled, QList<int>{0}); // the layout looks at that block again (once)
        chat.links->processNow();
        QCOMPARE(chat.restyled, QList<int>{0});
    }

    void moduleSwapAndUnload()
    {
        QObject owner; // TeamSpeak's documents outlive the swap (QTextEdit deletes only a document it parents)
        Chat    chat(600, 300);
        auto*   first = new QTextDocument(&owner);
        setup(*first);
        chat.browser.setDocument(first);
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("first document: example.org"));
        const QStringList firstBefore = snapshot(first);
        chat.attach();
        chat.links->processNow();
        QCOMPARE(autolinkdoc::count(first), 1);
        // TeamSpeak swaps the document (its chat reloads its history).
        auto* second = new QTextDocument(&chat.browser);
        setup(*second);
        message(second, tschat::darkSkin(), QStringLiteral("second document: shopname.com and example.net"));
        const QStringList secondBefore = snapshot(second);
        chat.browser.setDocument(second);
        chat.links->afterScan(&chat.browser); // the scan notices the swap
        chat.links->processNow();
        QCOMPARE(autolinkdoc::count(second), 2);
        QCOMPARE(autolinkdoc::count(first), 1); // the old one keeps its link until the unload
        // A message ending in a link and TeamSpeak's next line copies its format (E9); the view clicked on it.
        message(second, tschat::darkSkin(), QStringLiteral("ends with example.com"));
        chat.links->processNow();
        QTextCursor c(second);
        c.setPosition(findText(second, QStringLiteral("example.com")) + 2);
        chat.browser.setTextCursor(c);
        chat.browser.append(QStringLiteral("next line"));
        QVERIFY(autolinkdoc::isAutoLink(second->lastBlock().charFormat()));
        // Unload: everything given back, the timers gone, nothing posted left.
        message(second, tschat::darkSkin(), QStringLiteral("pending example.org/x"));
        QVERIFY(chat.links->earlyPending());
        QPointer<QTimer> early;
        for (QTimer* t : chat.links->findChildren<QTimer*>())
            early = t;
        QVERIFY(early);
        delete chat.links;
        chat.links = nullptr;
        QVERIFY(!early);
        QCoreApplication::sendPostedEvents();
        QCOMPARE(autolinkdoc::count(first), 0);
        QCOMPARE(autolinkdoc::count(second), 0);
        QVERIFY(!autolinkdoc::isAutoLink(second->lastBlock().charFormat()));
        for (QTextBlock b = second->begin(); b.isValid(); b = b.next())
            QVERIFY(!autolinkdoc::isAutoLink(b.charFormat()));
        QVERIFY(!autolinkdoc::isAutoLink(chat.browser.currentCharFormat()));
        QCOMPARE(snapshot(first), firstBefore);
        QVERIFY(snapshot(second).mid(0, secondBefore.size()) == secondBefore);
        QTest::qWait(40); // no timer of ours fires after the unload
    }

    // The module never lays a chat out to read it (QTextCursor::setPosition outside a document change does, up to its block):
    // a hidden chat that was never shown stays unlaid while its history is read, and a shown chat right after a zoom (a new
    // font: no line laid out) isn't laid out in one turn by a big change another module made.
    void moduleNeverLaysTheChatOut()
    {
        const auto laidOut = [](QTextDocument* doc) {
            int n = 0;
            for (QTextBlock b = doc->begin(); b.isValid(); b = b.next())
                n += b.layout() && b.layout()->lineCount() > 0 ? 1 : 0;
            return n;
        };
        {
            QTextBrowser hidden; // never shown, like a background server tab: Qt lays its document out lazily
            hidden.setOpenLinks(false);
            hidden.resize(600, 300);
            setup(*hidden.document(), 560);
            fillHistory(hidden.document(), 2000, 1000000); // one message with addresses, at the start
            const int before = laidOut(hidden.document());
            QVERIFY(before < 200);
            ChatAutoLink links{ChatAutoLink::Host()};
            links.attach(&hidden);
            links.runEarly();
            for (int guard = 0; guard < 1000 && links.hasWork(&hidden); ++guard)
                links.runStep();
            QVERIFY(!links.hasWork(&hidden));
            QCOMPARE(autolinkdoc::count(hidden.document()), 2);
            QVERIFY2(laidOut(hidden.document()) - before < 200, qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(laidOut(hidden.document()))));
        }
        {
            Chat chat(700, 500);
            fillHistory(chat.doc(), 2000, 1000000);
            chat.settle();
            chat.attach();
            chat.links->processNow();
            // Another module changed the second half of the chat (more than a step reads), then a zoom: another font, the
            // chat laid out again lazily from its top.
            QTextCursor half(chat.doc());
            half.setPosition(chat.doc()->findBlockByNumber(1000).position());
            half.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
            QTextCharFormat mark;
            mark.setProperty(QTextFormat::UserProperty + 0x0100, 1); // a format change of someone else's
            half.mergeCharFormat(mark);
            QFont f = chatFont();
            f.setPointSizeF(12.0);
            chat.doc()->setDefaultFont(f);
            const int before = laidOut(chat.doc());
            QVERIFY(before < 500);
            QVERIFY(chat.links->earlyPending());
            QElapsedTimer t;
            t.start();
            chat.links->runEarly();
            chat.links->runStep();
            const qint64 ms = t.elapsed();
            QVERIFY2(laidOut(chat.doc()) - before < 200, qPrintable(QStringLiteral("%1 -> %2").arg(before).arg(laidOut(chat.doc()))));
            QVERIFY2(ms < 50, qPrintable(QString::number(ms)));
        }
    }

    void moduleCleared()
    {
        Chat chat(600, 300);
        fillHistory(chat.doc(), 300, 3);
        chat.attach();
        QVERIFY(chat.links->hasWork(&chat.browser));
        chat.browser.clear(); // TeamSpeak clears the chat
        QTRY_VERIFY_WITH_TIMEOUT(!chat.links->hasWork(&chat.browser), 2000);
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("after clear: example.org"));
        QTRY_COMPARE_WITH_TIMEOUT(autolinkdoc::count(chat.doc()), 1, 2000);
    }

    // Your nickname written as an address in someone's message (mentions on, Cozy): the layout's mention pill and row mark,
    // as before 2.7.5, not a link, although our 0 ms pass comes before the layout's step (review).
    void moduleMentionFirst()
    {
        Chat chat(600, 300);
        chat.nick = QStringLiteral("shop.example.com");
        chat.attach();
        message(chat.doc(), tschat::darkSkin(), QStringLiteral("hi shop.example.com and example.org"), kBob, QStringLiteral("Bob"));
        QVERIFY(chat.links->earlyPending());
        chat.links->runEarly();
        QCOMPARE(ourLinks(chat.doc()), QStringList{QStringLiteral("example.org -> https://example.org")});
        layoutdoc::Env env = envFor(layoutart::Mode::Cozy, true);
        env.mentions       = true;
        env.ownNick        = chat.nick;
        env.ownUid         = kAlice;
        QVERIFY(layoutdoc::styleAll(chat.doc(), env) > 0);
        QVERIFY(layoutdoc::isMention(chat.doc()->lastBlock()));
        QVERIFY(formatAt(chat.doc(), findText(chat.doc(), QStringLiteral("shop.example.com")) + 2).hasProperty(layoutformat::kApplied)); // the pill
        // Without a nickname (mentions off, the classic look): linked.
        Chat other(600, 300);
        other.attach();
        message(other.doc(), tschat::darkSkin(), QStringLiteral("hi shop.example.com and example.org"), kBob, QStringLiteral("Bob"));
        other.links->runEarly();
        QCOMPARE(autolinkdoc::count(other.doc()), 2);
    }

    // Crafted long messages (TeamSpeak takes about 8,190 characters of ASCII text in one): the 0 ms pass on arrival and the
    // pass after another module's format change of that line stay within a step's budget (review: up to 5.2 s each).
    void moduleCraftedLines()
    {
        Chat chat(700, 500);
        chat.doc()->setDefaultStyleSheet(QString::fromLatin1(kLightSheet));
        fillHistory(chat.doc(), 200, 10);
        chat.settle();
        chat.attach();
        chat.links->processNow();
        QString chain = QStringLiteral("x.com?");
        for (int i = 0; i < 300; ++i)
            chain += QStringLiteral("(x.com?");
        chain += QStringLiteral("#tsm") + QString(5700, QLatin1Char(')'));
        QString queries;
        while (queries.size() + 6 <= 8140)
            queries += QStringLiteral("a.com?");
        QString paired;
        while (paired.size() + 9 <= 8150)
            paired += QStringLiteral("(a.com/x)");
        const QStringList bodies = {chain, queries + QStringLiteral("#tsm"), paired, QStringLiteral("a.com/") + QString(8000, QLatin1Char(')'))};
        for (const QString& body : bodies) {
            message(chat.doc(), tschat::darkSkin(), tschat::escaped(body));
            QVERIFY(chat.links->earlyPending());
            QElapsedTimer t;
            t.start();
            chat.links->runEarly();
            const qint64 early = t.nsecsElapsed() / 1000;
            // Another module edits that line (the layout styles it, dark mode recolours it): it is read again.
            QTextCursor c(chat.doc()->lastBlock());
            c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            QTextCharFormat mark;
            mark.setProperty(QTextFormat::UserProperty + 0x0100, 1);
            chat.mutating = true;
            c.mergeCharFormat(mark);
            chat.mutating = false;
            QVERIFY(chat.links->earlyPending());
            t.restart();
            chat.links->runEarly();
            const qint64 again = t.nsecsElapsed() / 1000;
            qInfo("%d characters: %lld us on arrival, %lld us read again", int(body.size()), early, again);
            QVERIFY2(early <= 8000 && again <= 8000, qPrintable(QStringLiteral("%1 characters: %2 us, %3 us").arg(body.size()).arg(early).arg(again)));
        }
        QCOMPARE(ourLinks(chat.doc()).last(), QStringLiteral("a.com/ -> https://a.com/"));
    }

    // Links far apart in one pass (the lines on screen and the newest at an attach while the reader is above the end; a new
    // line and the history higher up in one step) are made in separate edit blocks: Qt lays out again everything one edit
    // block spans (review: 0.4-1.5 s at an attach on a 5,000-message chat).
    void moduleFarApartEdits()
    {
        // The most blocks one change of ours spans (our edits run under the host's mutating flag).
        const auto watchSpans = [](Chat& chat, int* widest) {
            QObject::connect(chat.doc(), &QTextDocument::contentsChange, chat.doc(), [&chat, widest](int position, int, int added) {
                if (!chat.mutating || added <= 0)
                    return;
                const int first = chat.doc()->findBlock(position).blockNumber();
                const int last  = chat.doc()->findBlock(position + added - 1).blockNumber();
                *widest         = qMax(*widest, last - first + 1);
            });
        };
        for (const int percent : {20, 50}) {
            Chat chat(700, 500);
            chat.doc()->setDefaultStyleSheet(QString::fromLatin1(kLightSheet));
            fillHistory(chat.doc(), 5000);
            chat.settle();
            QScrollBar* bar = chat.browser.verticalScrollBar();
            bar->setValue(bar->maximum() * percent / 100);
            const int shown  = chat.doc()->documentLayout()->hitTest(QPointF(10, bar->value() + 10), Qt::FuzzyHit);
            const int onTop  = chat.doc()->findBlock(shown).blockNumber();
            int       widest = 0;
            watchSpans(chat, &widest);
            chat.attach();
            QVERIFY(chat.links->earlyPending());
            chat.links->runEarly(); // the lines on screen, then the newest
            int nearTop = 0;
            int nearEnd = 0;
            for (QTextBlock b = chat.doc()->begin(); b.isValid(); b = b.next()) {
                const int links = autolinkdoc::ours(b).size();
                nearTop += qAbs(b.blockNumber() - onTop) < 40 ? links : 0;
                nearEnd += b.blockNumber() > chat.doc()->blockCount() - 40 ? links : 0;
            }
            QVERIFY2(nearTop > 0 && nearEnd > 0, qPrintable(QStringLiteral("%1 on screen, %2 at the end").arg(nearTop).arg(nearEnd)));
            QVERIFY2(widest <= 2 * ChatAutoLink::kStepBlocks, qPrintable(QStringLiteral("%1 %: one edit block spans %2 blocks").arg(percent).arg(widest)));
            qInfo("reader at %d %%: the first pass %lld us, %d edit blocks, the longest %lld us, %d blocks read", percent, chat.links->stats().maxStepUs,
                  chat.links->stats().edits, chat.links->stats().maxEditUs, chat.links->stats().blocksRead);
            QVERIFY2(chat.links->stats().maxStepUs <= 8000, qPrintable(QStringLiteral("%1 %: %2 us").arg(percent).arg(chat.links->stats().maxStepUs)));
        }
        // A new line the 0 ms pass left (another module was editing then) and the history some 2,000 blocks above it: one
        // step.
        {
            Chat chat(700, 500);
            chat.doc()->setDefaultStyleSheet(QString::fromLatin1(kLightSheet));
            fillHistory(chat.doc(), 5000);
            chat.settle();
            chat.browser.verticalScrollBar()->setValue(chat.browser.verticalScrollBar()->maximum());
            chat.attach();
            chat.links->runEarly();
            for (int i = 0; i < 40 && chat.links->hasWork(&chat.browser); ++i)
                chat.links->runStep();
            QVERIFY(chat.links->hasWork(&chat.browser));
            int widest = 0;
            watchSpans(chat, &widest);
            message(chat.doc(), tschat::darkSkin(), QStringLiteral("new: shop.example.com"));
            chat.mutating = true;
            chat.links->runEarly(); // someone edits: the step reads it
            chat.mutating = false;
            QVERIFY(autolinkdoc::ours(chat.doc()->lastBlock()).isEmpty());
            QElapsedTimer t;
            t.start();
            chat.links->runStep();
            const qint64 us = t.nsecsElapsed() / 1000;
            QCOMPARE(autolinkdoc::ours(chat.doc()->lastBlock()).size(), 1);
            QVERIFY2(widest <= 2 * ChatAutoLink::kStepBlocks, qPrintable(QStringLiteral("one edit block spans %1 blocks").arg(widest)));
            qInfo("a new line and the history in one step: %lld us", us);
            QVERIFY2(us <= 8000, qPrintable(QString::number(us)));
        }
    }

    // ---- the cost (design 5.2): a 5,000-message history, 10 % of the messages with two addresses ----------------------

    void perf()
    {
        Chat plain(700, 500);
        Chat chat(700, 500);
        for (Chat* c : {&plain, &chat}) {
            c->doc()->setDefaultStyleSheet(QString::fromLatin1(kLightSheet));
            fillHistory(c->doc(), 5000);
            c->settle();
            c->browser.verticalScrollBar()->setValue(c->browser.verticalScrollBar()->maximum());
        }
        // The history, in steps.
        QElapsedTimer wall;
        wall.start();
        chat.attach();
        int           steps = 0;
        QList<qint64> stepUs;
        for (; steps < 2000 && chat.links->hasWork(&chat.browser); ++steps) {
            QElapsedTimer one;
            one.start();
            chat.links->runStep();
            stepUs << one.nsecsElapsed() / 1000;
        }
        const qint64 historyMs = wall.elapsed();
        QStringList longest;
        for (int i = 0; i < stepUs.size(); ++i) {
            if (stepUs.at(i) > 4000)
                longest << QStringLiteral("#%1: %2 us").arg(i).arg(stepUs.at(i));
        }
        qInfo("steps over 4 ms: %s", qPrintable(longest.join(QLatin1String(", "))));
        // The newest replydoc::kMaxBlocks messages only (older ones stay as TeamSpeak shows them): 400 of them with two.
        QCOMPARE(replydoc::kMaxBlocks, 4000);
        QCOMPARE(autolinkdoc::count(chat.doc()), 800);
        const qint64 maxStepUs = chat.links->stats().maxStepUs;
        qInfo("history: %lld ms in %d steps, longest step %lld us (its longest edit block %lld us), %d blocks read", historyMs, steps, maxStepUs,
              chat.links->stats().maxEditUs, chat.links->stats().blocksRead);
        QVERIFY2(historyMs <= 600, qPrintable(QString::number(historyMs)));
        QVERIFY2(maxStepUs <= 8000, qPrintable(QString::number(maxStepUs)));
        QVERIFY(chatscroll::atBottom(&chat.browser));
        // A chat without any address: one full pass of reading.
        {
            QTextDocument none;
            setup(none);
            fillHistory(&none, 5000, 1000000);
            QElapsedTimer t;
            t.start();
            int links = 0;
            for (QTextBlock b = none.begin(); b.isValid(); b = b.next())
                links += autolinkdoc::linksIn(b).size();
            const qint64 us = t.nsecsElapsed() / 1000;
            qInfo("a 5,000-message chat without an address: %lld us to read", us);
            QCOMPARE(links, 2); // the two of message 0
            QVERIFY2(us <= 6000, qPrintable(QString::number(us)));
        }
        // A new message with two addresses (the 0 ms pass: reading and one edit block).
        qint64 worstUs = 0;
        qint64 sumUs   = 0;
        for (int i = 0; i < 20; ++i) {
            message(chat.doc(), tschat::darkSkin(), QStringLiteral("new %1: shop.example.com and example.org/x%1").arg(i));
            QVERIFY(chat.links->earlyPending());
            QElapsedTimer t;
            t.start();
            chat.links->runEarly();
            const qint64 us = t.nsecsElapsed() / 1000;
            worstUs         = qMax(worstUs, us);
            sumUs += us;
        }
        qInfo("a new message: average %lld us, worst %lld us", sumUs / 20, worstUs);
        QCOMPARE(autolinkdoc::count(chat.doc()), 840);
        QVERIFY2(worstUs <= 2000, qPrintable(QString::number(worstUs)));
        // A zoom (another font: the whole chat laid out again), linked against plain; best of three.
        const auto relayout = [](Chat* c, int round) {
            QFont f = chatFont();
            f.setPointSizeF(round % 2 ? 10.0 : 9.0);
            QElapsedTimer t;
            t.start();
            c->doc()->setDefaultFont(f);
            c->doc()->documentLayout()->documentSize();
            return t.nsecsElapsed() / 1000;
        };
        qint64 bestPlain  = LLONG_MAX;
        qint64 bestLinked = LLONG_MAX;
        for (int round = 1; round <= 3; ++round) {
            bestPlain  = qMin(bestPlain, relayout(&plain, round));
            bestLinked = qMin(bestLinked, relayout(&chat, round));
        }
        qInfo("zoom relayout: plain %lld us, linked %lld us (%.3f)", bestPlain, bestLinked, double(bestLinked) / double(bestPlain));
        QVERIFY2(double(bestLinked) / double(bestPlain) <= 1.10, qPrintable(QStringLiteral("%1 / %2").arg(bestLinked).arg(bestPlain)));
        // Dark mode on and off, linked against plain; best of three.
        const DarkMaps maps   = darkMaps();
        const auto     toggle = [&maps](Chat* c) {
            QElapsedTimer t;
            t.start();
            darkchat::recolor(c->doc(), maps.forward, true);
            darkchat::recolor(c->doc(), maps.back, false);
            return t.nsecsElapsed() / 1000;
        };
        qint64 darkPlain  = LLONG_MAX;
        qint64 darkLinked = LLONG_MAX;
        for (int round = 0; round < 3; ++round) {
            darkPlain  = qMin(darkPlain, toggle(&plain));
            darkLinked = qMin(darkLinked, toggle(&chat));
        }
        qInfo("dark on and off: plain %lld us, linked %lld us (%.3f)", darkPlain, darkLinked, double(darkLinked) / double(darkPlain));
        QVERIFY2(double(darkLinked) / double(darkPlain) <= 1.15, qPrintable(QStringLiteral("%1 / %2").arg(darkLinked).arg(darkPlain)));
        // Give-back (the unload).
        QElapsedTimer t;
        t.start();
        delete chat.links;
        chat.links             = nullptr;
        const qint64 giveBackMs = t.elapsed();
        qInfo("give-back of 840 links: %lld ms", giveBackMs);
        QCOMPARE(autolinkdoc::count(chat.doc()), 0);
        QVERIFY2(giveBackMs <= 150, qPrintable(QString::number(giveBackMs)));
    }
};

TSMEDIA_REGISTER_TEST(TestAutoLink)
#include "tst_autolink.moc"
