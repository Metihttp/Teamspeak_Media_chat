#pragma once

// 2.7.5: bare web addresses in TeamSpeak's chats become links (the chat module; autolinkdoc.h changes the documents,
// autolink.h finds the addresses). Owned by ChatIntegration, which hands over every chat view (attach, documentSwapped)
// and runs afterScan in every scan (after the text spoilers, before the text reactions, link previews and the layout).
//  * A new line is linked before TeamSpeak paints it and before the chat layout styles it: our watcher of the
//    document's changes is connected before the layout's (attach comes first), and an insert starts an owned 0 ms timer
//    (never an edit inside the signal). A block the layout styled before we linked it is handed to the layout again
//    (Host::linked).
//  * What a chat holds already (a load, a document TeamSpeak swapped in, a big change by another module) is read in
//    steps on an owned 16 ms timer, newest first, the blocks on screen first (the first step right away on the 0 ms
//    timer, before the layout's first step): at most 50 blocks, 48 links or 2 ms of reading per step. The links of a
//    step are made in one edit block per run of links close together (Qt lays out again all that one edit block spans,
//    so the lines on screen and the newest, or a new line and the history, never share one). Only the newest
//    replydoc::kMaxBlocks blocks.
//  * Edits run under ChatIntegration's "mutating" flag (no rescan; the layout leaves them alone) and our own flag (our
//    watcher ignores them). They change formats only (no position moves); a skin whose links have another font keeps
//    the reader's place (also in a hidden chat that is laid out: a background tab shows its place again).
//  * An address over a mention of your nickname (where the layout marks mentions: Host::mentionNick) stays text: the
//    layout's pill and row mark come as without links.
//  * Unload: every document (also those TeamSpeak swapped out) given back as TeamSpeak had it, the timers stopped and
//    deleted, nothing pending.
// No setting, no network: a link is TeamSpeak's anchor, opened by TeamSpeak's own click handling. QtWidgets; no
// ChatIntegration in it (Host), so the tests run it on TeamSpeak-like chats.

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QRgb>
#include <QString>
#include <QStringList>
#include <QTextCursor>
#include <QVector>

#include <functional>

#include "autolinkdoc.h"

class QTextBlock;
class QTextBrowser;
class QTextDocument;
class QTimer;

class ChatAutoLink : public QObject
{
    Q_OBJECT

  public:
    struct Host {
        std::function<bool()>                         othersMutating; // ChatIntegration, ChatEmoji or ChatLayout edit a chat now
        std::function<bool(bool)>                     setMutating;    // ChatIntegration's flag around our edits (returns the one before)
        std::function<void(QTextBrowser*, int block)> linked;         // we linked in a block the chat layout styled already
        std::function<QString(QTextBrowser*)>         mentionNick;    // the layout's nickname for mentions there (optional)
    };
    struct Stats {
        int    links      = 0; // made since the start
        int    steps      = 0; // history steps run
        int    early      = 0; // 0 ms passes run
        int    blocksRead = 0;
        int    restyles   = 0; // blocks handed to the layout again
        qint64 maxStepUs  = 0; // the longest step or pass (reading and editing)
        qint64 maxEditUs  = 0; // the longest edit block of one (the chat laid out again where it changed)
        int    edits      = 0; // edit blocks run
    };

    // Per step at most (also the 0 ms pass for new lines). A step's edit block lays out again what it spans and walks the
    // chat's blocks after it (measured: about 5 ms 4,000 blocks above the end of a laid-out chat), so 50 blocks keep a step
    // well under 8 ms.
    static constexpr int kStepBlocks = 50;
    static constexpr int kStepLinks  = 48;
    static constexpr int kStepUs     = 2000; // of reading
    static constexpr int kStepMs     = 16;   // between history steps
    // One edit block holds a run of links whose blocks are at most kRunGap apart and kRunSpan from its first: what one step
    // reads together (a history step's blocks, the lines on screen) shares one, and the walk over the blocks after it is
    // paid once; groups far apart (the lines on screen and the newest, a new line and the history) never share one.
    static constexpr int kRunGap  = kStepBlocks;
    static constexpr int kRunSpan = 64;

    explicit ChatAutoLink(Host host, QObject* parent = nullptr);
    ~ChatAutoLink() override; // everything given back, the timers stopped

    void attach(QTextBrowser* browser);
    void documentSwapped(QTextBrowser* browser);
    void afterScan(QTextBrowser* browser);
    bool hasWork(QTextBrowser* browser) const; // something still to read (the load hold waits for it)

    // ---- also for tests and the live-test driver ----------------------------------------------------------------
    bool  earlyPending() const;
    bool  stepPending() const;
    void  runEarly();                               // what the 0 ms timer runs
    void  runStep();                                // what the step timer runs
    void  processNow(QTextBrowser* browser = nullptr); // everything still to read, now (all views without a browser)
    Stats stats() const { return m_stats; }
    // Our links of the chat: "block <n>: <text> -> <href>" (the driver's dump; test builds only print it).
    QStringList describe(QTextBrowser* browser) const;
    void        giveBackAll();

  private:
    struct Range {
        QTextCursor from; // keeps its position on an insert there
        QTextCursor to;
    };
    struct View {
        QPointer<QTextBrowser>  browser;
        QPointer<QTextDocument> document;
        QVector<Range>          dirty;           // changed since read (at most kMaxRanges, then merged)
        QTextCursor             history;         // the history pass reads this block and those before it next
        bool                    historyActive = false;
        bool                    screenFirst   = false; // the blocks on screen first at the next step
        // The look of a link under the document's style sheet and the palette's link colour (lookFor is a probe).
        bool                    lookValid = false;
        QString                 lookSheet;
        QRgb                    lookLink = 0;
        autolinkdoc::Look       look;
    };

    struct Budget; // what a pass or step may still read (chatautolink.cpp)

    View* viewFor(QTextBrowser* browser);
    void  watch(View& view);
    void  startHistory(View& view);
    const autolinkdoc::Look& lookOf(View& view);
    bool  usable(const View& view) const;
    bool  hasWork(const View& view) const;
    // Reads view's dirty ranges, then (readHistory) its history, while the budget lasts; the links found go to links.
    void  readDirty(View& view, Budget& budget, QVector<autolinkdoc::Link>* links);
    void  readHistory(View& view, Budget& budget, QVector<autolinkdoc::Link>* links);
    void  readBlock(const QTextBlock& block, Budget& budget, QVector<autolinkdoc::Link>* links);
    void  edit(View& view, const QVector<autolinkdoc::Link>& links);
    // Reads and links one view within budget (one edit block).
    void  pass(View& view, Budget& budget, bool history);
    void  scheduleStep();
    bool  anyWork() const;

    Host                             m_host;
    QHash<QTextBrowser*, View>       m_views;
    QVector<QPointer<QTextDocument>> m_documents; // every document we linked in (swapped-out ones too)
    QTimer*                          m_early    = nullptr;
    QTimer*                          m_step     = nullptr;
    bool                             m_editing  = false; // our own edits (not noted as changes)
    bool                             m_shutdown = false;
    Stats                            m_stats;
};
