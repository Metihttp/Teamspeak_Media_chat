#include "chatautolink.h"

#include <QAbstractTextDocumentLayout>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QPalette>
#include <QScrollBar>
#include <QSet>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextLayout>
#include <QTimer>

#include <algorithm>
#include <climits>

#include "chatscroll.h"
#include "layoutformat.h"
#include "replydoc.h"

namespace {

constexpr int kMaxRanges = 64; // dirty ranges per chat; more are merged into one

} // namespace

struct ChatAutoLink::Budget {
    int           blocks = kStepBlocks;
    int           links  = kStepLinks;
    qint64        us     = kStepUs;
    QElapsedTimer clock;
    QSet<int>     read; // block numbers read in this pass of one view (a block is read once)
    QString       nick; // the layout's nickname for mentions in this view (Host::mentionNick)

    Budget() { clock.start(); }
    bool spent() const { return blocks <= 0 || links <= 0 || clock.nsecsElapsed() / 1000 >= us; }
};

ChatAutoLink::ChatAutoLink(Host host, QObject* parent)
    : QObject(parent)
    , m_host(std::move(host))
{
    m_early = new QTimer(this);
    m_early->setSingleShot(true);
    m_early->setInterval(0);
    connect(m_early, &QTimer::timeout, this, &ChatAutoLink::runEarly);
    m_step = new QTimer(this);
    m_step->setSingleShot(true);
    m_step->setInterval(kStepMs);
    connect(m_step, &QTimer::timeout, this, &ChatAutoLink::runStep);
}

ChatAutoLink::~ChatAutoLink()
{
    m_shutdown = true;
    m_early->stop();
    m_step->stop();
    giveBackAll();
    for (const QPointer<QTextDocument>& doc : qAsConst(m_documents)) {
        if (doc)
            disconnect(doc.data(), nullptr, this, nullptr);
    }
    m_views.clear();
    m_documents.clear();
}

ChatAutoLink::View* ChatAutoLink::viewFor(QTextBrowser* browser)
{
    auto it = m_views.find(browser);
    return it == m_views.end() ? nullptr : &it.value();
}

bool ChatAutoLink::usable(const View& view) const
{
    return view.browser && view.document && view.browser->document() == view.document;
}

bool ChatAutoLink::hasWork(const View& view) const
{
    return usable(view) && (!view.dirty.isEmpty() || view.historyActive);
}

bool ChatAutoLink::hasWork(QTextBrowser* browser) const
{
    auto it = m_views.constFind(browser);
    return it != m_views.constEnd() && !m_shutdown && hasWork(it.value());
}

bool ChatAutoLink::anyWork() const
{
    for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it) {
        if (hasWork(it.value()))
            return true;
    }
    return false;
}

bool ChatAutoLink::earlyPending() const
{
    return m_early->isActive();
}

bool ChatAutoLink::stepPending() const
{
    return m_step->isActive();
}

void ChatAutoLink::attach(QTextBrowser* browser)
{
    if (!browser || m_views.contains(browser) || m_shutdown)
        return;
    View v;
    v.browser  = browser;
    v.document = browser->document();
    m_views.insert(browser, v);
    View& view = m_views[browser];
    m_documents.removeAll(QPointer<QTextDocument>());
    if (!m_documents.contains(QPointer<QTextDocument>(view.document)))
        m_documents.append(view.document);
    watch(view);
    connect(browser, &QObject::destroyed, this, [this, browser] { m_views.remove(browser); });
    startHistory(view); // what the chat holds already
}

void ChatAutoLink::documentSwapped(QTextBrowser* browser)
{
    View* view = viewFor(browser);
    if (!view || m_shutdown || view->document == browser->document())
        return;
    // The old document keeps its links (TeamSpeak may show it again); it is given back on unload.
    view->document  = browser->document();
    view->dirty.clear();
    view->lookValid = false;
    m_documents.removeAll(QPointer<QTextDocument>());
    if (!m_documents.contains(QPointer<QTextDocument>(view->document)))
        m_documents.append(view->document);
    watch(*view);
    startHistory(*view);
}

// QTextCursor::setPosition outside a document change works out the cursor's x, which lays the document out up to that
// block when its lines aren't laid out (a hidden chat, any chat right after a zoom): a whole chat in one turn. So the
// cursors are moved only inside contentsChange (Qt skips that there) and are otherwise made from a block (QTextCursor's
// block constructor does no layout).
void ChatAutoLink::watch(View& view)
{
    QTextDocument* doc = view.document;
    if (!doc)
        return;
    disconnect(doc, &QTextDocument::contentsChange, this, nullptr);
    connect(doc, &QTextDocument::contentsChange, this, [this, doc](int position, int removed, int added) {
        if (m_editing || m_shutdown)
            return;
        const int  last    = qMax(0, doc->characterCount() - 1);
        const bool cleared = removed > 0 && doc->characterCount() <= 1;
        for (auto it = m_views.begin(); it != m_views.end(); ++it) {
            View& v = it.value();
            if (v.document != doc)
                continue;
            if (cleared) { // TeamSpeak cleared the chat
                v.dirty.clear();
                v.historyActive = false;
                continue;
            }
            if (added <= 0)
                continue; // text went: nothing new to read (TeamSpeak's line limit)
            const int from = qBound(0, position, last);
            const int to   = qBound(0, position + added, last);
            if (!v.dirty.isEmpty() && from >= v.dirty.last().from.position() && from <= v.dirty.last().to.position() + 1) {
                if (to > v.dirty.last().to.position())
                    v.dirty.last().to.setPosition(to); // one insert in several signals (TeamSpeak's new line)
                continue;
            }
            Range r;
            r.from = QTextCursor(doc);
            r.from.setPosition(from);
            r.from.setKeepPositionOnInsert(true);
            r.to = QTextCursor(doc);
            r.to.setPosition(to);
            v.dirty.append(r);
            if (v.dirty.size() > kMaxRanges) { // a lot at once: one range over all of it
                int lo = INT_MAX;
                int hi = 0;
                for (const Range& d : qAsConst(v.dirty)) {
                    lo = qMin(lo, d.from.position());
                    hi = qMax(hi, d.to.position());
                }
                v.dirty.resize(1);
                v.dirty.first().from.setPosition(lo);
                v.dirty.first().to.setPosition(hi);
            }
        }
        // Linked before TeamSpeak paints it and before the chat layout styles it (its step is posted after this one; a
        // 0 ms timer already queued keeps its place in the queue). Never an edit inside this signal.
        if (added > 0 && !cleared && !m_early->isActive())
            m_early->start();
    });
}

void ChatAutoLink::startHistory(View& view)
{
    if (!view.document || view.document->isEmpty()) {
        view.historyActive = false;
        return;
    }
    view.history = QTextCursor(view.document->lastBlock()); // never setPosition here (below)
    view.historyActive = true;
    view.screenFirst   = true;
    if (!m_early->isActive())
        m_early->start(); // its first step right away (runEarly), the rest in steps
    scheduleStep();
}

void ChatAutoLink::scheduleStep()
{
    if (!m_shutdown && !m_step->isActive())
        m_step->start();
}

const autolinkdoc::Look& ChatAutoLink::lookOf(View& view)
{
    const QString sheet = view.document ? view.document->defaultStyleSheet() : QString();
    const QRgb    link  = QGuiApplication::palette().color(QPalette::Link).rgba();
    if (!view.lookValid || view.lookLink != link || view.lookSheet != sheet) {
        view.look      = autolinkdoc::lookFor(view.document.data());
        view.lookSheet = sheet;
        view.lookLink  = link;
        view.lookValid = true;
    }
    return view.look;
}

void ChatAutoLink::readBlock(const QTextBlock& block, Budget& budget, QVector<autolinkdoc::Link>* links)
{
    const int number = block.blockNumber();
    if (budget.read.contains(number))
        return;
    budget.read.insert(number);
    --budget.blocks;
    ++m_stats.blocksRead;
    const QVector<autolinkdoc::Link> found = autolinkdoc::linksIn(block, budget.nick);
    budget.links -= found.size();
    *links += found;
}

void ChatAutoLink::readDirty(View& view, Budget& budget, QVector<autolinkdoc::Link>* links)
{
    QTextDocument* doc          = view.document.data();
    const int      firstAllowed = qMax(0, doc->blockCount() - replydoc::kMaxBlocks);
    while (!view.dirty.isEmpty() && !budget.spent()) {
        Range&     r  = view.dirty.first();
        const int  to = r.to.position();
        QTextBlock b  = doc->findBlock(r.from.position());
        if (b.isValid() && b.blockNumber() < firstAllowed)
            b = doc->findBlockByNumber(firstAllowed);
        while (b.isValid() && b.position() <= to && !budget.spent()) {
            readBlock(b, budget, links);
            b = b.next();
        }
        if (!b.isValid() || b.position() > to) {
            view.dirty.removeFirst();
        } else { // the rest at the next step
            r.from = QTextCursor(b);
            r.from.setKeepPositionOnInsert(true);
        }
    }
}

void ChatAutoLink::readHistory(View& view, Budget& budget, QVector<autolinkdoc::Link>* links)
{
    if (!view.historyActive)
        return;
    QTextDocument* doc          = view.document.data();
    QTextBrowser*  browser      = view.browser.data();
    const int      firstAllowed = qMax(0, doc->blockCount() - replydoc::kMaxBlocks);
    if (view.screenFirst) {
        // A chat the reader looks at above its end: the lines on screen first.
        view.screenFirst = false;
        if (browser->isVisible() && !chatscroll::atBottom(browser)) {
            const qreal top    = browser->verticalScrollBar()->value();
            const qreal bottom = top + browser->viewport()->height();
            const int   hit    = doc->documentLayout()->hitTest(QPointF(doc->documentMargin() + 1, top + 1), Qt::FuzzyHit);
            for (QTextBlock b = doc->findBlock(qMax(0, hit)); b.isValid() && !budget.spent(); b = b.next()) {
                if (doc->documentLayout()->blockBoundingRect(b).top() > bottom)
                    break;
                if (b.blockNumber() >= firstAllowed)
                    readBlock(b, budget, links);
            }
        }
    }
    while (view.historyActive && !budget.spent()) {
        const QTextBlock b = doc->findBlock(view.history.position());
        if (!b.isValid() || b.blockNumber() < firstAllowed) {
            view.historyActive = false;
            break;
        }
        readBlock(b, budget, links);
        const QTextBlock before = b.previous();
        if (!before.isValid() || before.blockNumber() < firstAllowed)
            view.historyActive = false;
        else
            view.history = QTextCursor(before);
    }
}

void ChatAutoLink::edit(View& view, const QVector<autolinkdoc::Link>& links)
{
    QTextBrowser*  browser = view.browser.data();
    QTextDocument* doc     = view.document.data();
    if (links.isEmpty() || !browser || !doc)
        return;
    const autolinkdoc::Look& look = lookOf(view);
    // Blocks the chat layout styled before we linked in them (it doesn't see our edits: they are "mutating").
    QVector<int> styled;
    for (const autolinkdoc::Link& link : links) {
        if (!styled.contains(link.block) && layoutformat::leadOf(doc->findBlockByNumber(link.block)).styled)
            styled.append(link.block);
    }
    // A skin whose links have another font moves text: the reader's place is kept (the line at the view's top, or the
    // end), without laying the whole chat out: in a chat on screen, and in a hidden one that is laid out (a background
    // tab; its place shows again when it does). A hidden chat never laid out has no place yet (Qt lays it out lazily).
    chatscroll::TextPlace place;
    const QTextLayout*    lastLines = doc->lastBlock().layout();
    const bool            keepPlace = look.metric && (browser->isVisible() || (lastLines && lastLines->lineCount() > 0));
    if (keepPlace)
        place = chatscroll::captureText(browser);
    // One edit block per run of links close together: Qt lays out again everything one edit block spans (the lines on
    // screen and the newest in one would be the whole chat between them).
    QVector<autolinkdoc::Link> sorted = links;
    std::sort(sorted.begin(), sorted.end(), [](const autolinkdoc::Link& a, const autolinkdoc::Link& b) { return a.start < b.start; });
    const bool was = m_host.setMutating ? m_host.setMutating(true) : false;
    m_editing      = true;
    int made       = 0;
    for (int from = 0; from < sorted.size();) {
        int to = from + 1;
        while (to < sorted.size() && sorted.at(to).block - sorted.at(to - 1).block <= kRunGap && sorted.at(to).block - sorted.at(from).block <= kRunSpan)
            ++to;
        QElapsedTimer clock;
        clock.start();
        QTextCursor batch(doc);
        batch.beginEditBlock();
        made += autolinkdoc::apply(doc, sorted.mid(from, to - from), look);
        batch.endEditBlock();
        m_stats.maxEditUs = qMax(m_stats.maxEditUs, clock.nsecsElapsed() / 1000);
        ++m_stats.edits;
        from = to;
    }
    m_editing = false;
    if (m_host.setMutating)
        m_host.setMutating(was);
    m_stats.links += made;
    if (keepPlace) {
        // (The range is synced only when the place needs it: at the end, or a line now below the old range's end.)
        QScrollBar* bar = browser->verticalScrollBar();
        if (place.bottom) {
            chatscroll::toBottom(browser);
        } else if (!place.cursor.isNull() && place.cursor.document() == doc) {
            const qreal top = chatscroll::lineTopOf(doc, place.cursor.position());
            if (top >= 0) {
                const int value = qRound(top + place.offset);
                if (value > bar->maximum())
                    chatscroll::syncRange(browser);
                bar->setValue(value);
            }
        }
    }
    if (made > 0 && m_host.linked) {
        for (const int block : qAsConst(styled)) {
            m_host.linked(browser, block);
            ++m_stats.restyles;
        }
    }
}

void ChatAutoLink::pass(View& view, Budget& budget, bool history)
{
    if (!usable(view))
        return;
    budget.read.clear();
    budget.nick = m_host.mentionNick ? m_host.mentionNick(view.browser.data()) : QString();
    QVector<autolinkdoc::Link> links;
    readDirty(view, budget, &links);
    if (history)
        readHistory(view, budget, &links);
    edit(view, links);
}

void ChatAutoLink::runEarly()
{
    if (m_shutdown)
        return;
    if (m_host.othersMutating && m_host.othersMutating()) {
        scheduleStep(); // someone edits a chat right now (normally never: edits are synchronous): the next step reads it
        return;
    }
    ++m_stats.early;
    QElapsedTimer clock;
    clock.start();
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        // New lines; and the first step of a history just started (a load, a swapped document), so the lines on screen and
        // the newest are linked before the chat layout's first step styles them (it would have to style them again).
        const bool history = it->historyActive && it->screenFirst;
        if (it->dirty.isEmpty() && !history)
            continue;
        Budget budget;
        pass(it.value(), budget, history);
    }
    m_stats.maxStepUs = qMax(m_stats.maxStepUs, clock.nsecsElapsed() / 1000);
    if (anyWork())
        scheduleStep();
}

void ChatAutoLink::runStep()
{
    if (m_shutdown)
        return;
    if (m_host.othersMutating && m_host.othersMutating()) {
        scheduleStep();
        return;
    }
    QElapsedTimer clock;
    clock.start();
    // Visible chats first; one budget for the whole step.
    QVector<View*> order;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (!hasWork(it.value()))
            continue;
        if (it->browser->isVisible())
            order.prepend(&it.value());
        else
            order.append(&it.value());
    }
    if (order.isEmpty())
        return;
    ++m_stats.steps;
    Budget budget;
    for (View* view : qAsConst(order)) {
        if (budget.spent())
            break;
        pass(*view, budget, true);
    }
    m_stats.maxStepUs = qMax(m_stats.maxStepUs, clock.nsecsElapsed() / 1000);
    if (anyWork())
        scheduleStep();
}

void ChatAutoLink::afterScan(QTextBrowser* browser)
{
    View* view = viewFor(browser);
    if (!view || m_shutdown)
        return;
    if (view->document != browser->document())
        documentSwapped(browser);
    if (!hasWork(*view) || (m_host.othersMutating && m_host.othersMutating()))
        return;
    // What the 0 ms pass hasn't read yet, and one step of the history.
    QElapsedTimer clock;
    clock.start();
    Budget budget;
    pass(*view, budget, true);
    m_stats.maxStepUs = qMax(m_stats.maxStepUs, clock.nsecsElapsed() / 1000);
    if (anyWork())
        scheduleStep();
}

void ChatAutoLink::processNow(QTextBrowser* browser)
{
    if (m_shutdown)
        return;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (browser && it.key() != browser)
            continue;
        for (int guard = 0; hasWork(it.value()) && guard < 100000; ++guard) {
            Budget budget;
            pass(it.value(), budget, true);
        }
    }
}

void ChatAutoLink::giveBackAll()
{
    const bool was = m_host.setMutating ? m_host.setMutating(true) : false;
    m_editing      = true;
    for (const QPointer<QTextDocument>& doc : qAsConst(m_documents)) {
        if (!doc)
            continue;
        QTextBrowser* view = nullptr;
        for (auto it = m_views.constBegin(); it != m_views.constEnd() && !view; ++it) {
            if (it->browser && it->browser->document() == doc)
                view = it->browser.data();
        }
        autolinkdoc::giveBack(doc.data(), view);
    }
    m_editing = false;
    if (m_host.setMutating)
        m_host.setMutating(was);
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        it->dirty.clear();
        it->historyActive = false;
    }
}

QStringList ChatAutoLink::describe(QTextBrowser* browser) const
{
    QStringList out;
    if (!browser)
        return out;
    QTextDocument* doc = browser->document();
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        for (const autolinkdoc::Link& l : autolinkdoc::ours(b))
            out << QString::fromLatin1("block %1: %2 -> %3").arg(l.block).arg(b.text().mid(l.start - b.position(), l.end - l.start), l.href);
    }
    return out;
}
