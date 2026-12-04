#include "chatlayout.h"

#include <QAbstractButton>
#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDir> // 2.3 chat-visuals: avatar files
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QHelpEvent>
#include <QImageReader>
#include <QRunnable>
#include <QThreadPool>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QRandomGenerator>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextFrame>
#include <QTextLayout>
#include <QTimer>
#include <QToolTip>
#include <QUrl>

#include <algorithm>
#include <climits>
#include <functional>
#include <utility>

#include "actionbar.h"
#include "chatemoji.h"
#include "chatintegration.h"
#include "chatreactions.h"
#include "chattextreactions.h" // 2.3 text reactions
#include "chatreplies.h"
#include "chatscroll.h"
#include "darkchat.h"    // 2.7 dark mode: keptSerial
#include "emojirender.h" // pictures the worker drew (emoji in names)
#include "emojitext.h"   // emoji in names still on their way
#include "chatavatars.h"   // 2.3 chat-visuals: avatars
#include "layoutbubbles.h" // 2.3 chat-visuals: bubbles and pills
#include "i18n.h"
#include "replydoc.h"
#include "settings.h"
#include "ts3api.h"
#include "uiutil.h"

namespace {

using layoutart::Mode;
using layoutdoc::RowType;

constexpr int    kStepMs        = 4;   // work per step
constexpr int    kStepEveryMs   = 16;
constexpr int    kPaintBudgetMs = 8;   // pictures drawn right before one paint
constexpr int    kMaxRendered   = 40;  // pictures kept per chat before those off screen go back to blank
constexpr int    kMaxArrivals   = 512;
constexpr int    kMaxBurst      = 64;  // lines appended in one turn of the event loop, at most (more: history)
constexpr int    kMinBarWidth   = 240; // narrower chats get no action bar
constexpr int    kBarRight      = 12;
constexpr int    kResizeMs      = 180; // a new chat width is applied once resizing pauses

QTextCharFormat formatAt(QTextDocument* doc, int position)
{
    QTextCursor c(doc);
    c.setPosition(position);
    c.setPosition(position + 1, QTextCursor::KeepAnchor);
    return c.charFormat();
}

// Where Qt draws an inline picture of ours on its line (relative to the block's layout), by its alignment:
// AlignBottom (compact heads) on the line's bottom, AlignMiddle (cozy system rows) around the middle of the
// x-height, anything else with its bottom on the baseline.
qreal pictureTop(const QTextLine& line, const QTextImageFormat& image)
{
    switch (image.verticalAlignment()) {
    case QTextCharFormat::AlignBottom:
        return line.y() + line.height() - image.height();
    case QTextCharFormat::AlignMiddle: {
        const QFontMetricsF fm(image.font());
        return line.y() + line.ascent() - (image.height() + fm.xHeight() / 2.0) / 2.0;
    }
    default:
        return line.y() + line.ascent() - image.height();
    }
}

bool isBodyLink(const QTextCharFormat& f)
{
    if (!f.isAnchor() || f.isImageFormat())
        return false;
    const QString href = f.anchorHref();
    return !layoutformat::isClientHref(href) && !href.contains(QLatin1String("ts3file"), Qt::CaseInsensitive);
}

// A mouse-transparent layer over the chat for skins that paint over what we put under the text.
class Overlay : public QWidget
{
  public:
    Overlay(QWidget* viewport, std::function<void(QPainter&, const QRegion&)> paint)
        : QWidget(viewport)
        , m_paint(std::move(paint))
    {
        setObjectName(QString::fromLatin1("tsmediaLayoutOverlay")); // swept at shutdown with our other widgets
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        setGeometry(viewport->rect());
        show();
    }

  protected:
    void paintEvent(QPaintEvent* event) override
    {
        QPainter p(this);
        if (m_paint)
            m_paint(p, event->region());
    }

  private:
    std::function<void(QPainter&, const QRegion&)> m_paint;
};

} // namespace

// ============================================================================================
// Life
// ============================================================================================

ChatLayout::ChatLayout(ChatIntegration* chat, Core* core)
    : QObject(chat)
    , m_chat(chat)
    , m_core(core)
{
    m_tag = QString::number(QRandomGenerator::global()->generate(), 16);
    const Settings& s = Settings::instance();
    m_mode            = static_cast<Mode>(qBound(0, s.chatLayout, 2));
    m_group           = s.chatGroupMessages;
    m_introDone       = s.chatLayoutIntroShown;

    // Emoji in names drawn as text until their pictures arrive: drawn again then.
    if (emoji::ImageNotifier* n = emoji::notifier()) {
        connect(n, &emoji::ImageNotifier::imagesReady, this, [this] {
            for (auto v = m_views.begin(); v != m_views.end(); ++v) {
                ++v->renderStamp;
                if (v->browser && v->browser->isVisible() && m_mode != Mode::Classic)
                    v->browser->viewport()->update();
            }
        });
    }

    // Owned timers only: they stop with us while the DLL is still loaded.
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &ChatLayout::step);

    // "Today" and "Yesterday" move on at midnight.
    m_midnight = new QTimer(this);
    m_midnight->setSingleShot(true);
    connect(m_midnight, &QTimer::timeout, this, [this] {
        for (auto it = m_views.begin(); it != m_views.end(); ++it)
            refreshEnv(it.value());
        schedule(0);
        const QDateTime now      = QDateTime::currentDateTime();
        const QDateTime midnight = QDateTime(now.date().addDays(1), QTime(0, 0, 1));
        m_midnight->start(static_cast<int>(qBound<qint64>(1000, now.msecsTo(midnight), 24LL * 3600 * 1000)));
    });
    {
        const QDateTime now      = QDateTime::currentDateTime();
        const QDateTime midnight = QDateTime(now.date().addDays(1), QTime(0, 0, 1));
        m_midnight->start(static_cast<int>(qBound<qint64>(1000, now.msecsTo(midnight), 24LL * 3600 * 1000)));
    }

    // Avatars (P2): one worker, owned (waited for before we go).
    m_pool = new QThreadPool(this);
    m_pool->setMaxThreadCount(1);
    m_pool->setExpiryTimeout(5000);

    m_resize = new QTimer(this);
    m_resize->setSingleShot(true);
    m_resize->setInterval(kResizeMs);
    connect(m_resize, &QTimer::timeout, this, [this] {
        for (auto it = m_views.begin(); it != m_views.end(); ++it) {
            if (it->pendingWidth > 0) {
                it->pendingWidth = 0;
                it->styleKey.clear(); // the new width counts now
                refreshEnv(it.value());
            }
        }
        schedule(0);
    });
}

ChatLayout::~ChatLayout()
{
    // No worker of ours runs past this point (its results are posted to us and dropped with us).
    m_pool->clear();
    m_pool->waitForDone();
    m_timer->stop();
    m_midnight->stop();
    m_resize->stop();
    if (m_bar)
        delete m_bar.data();
    // The chats stay with TeamSpeak: every block back as TeamSpeak made it (one edit per chat).
    QSet<QTextDocument*> shown;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        View& v = it.value();
        if (v.overlayWidget)
            delete v.overlayWidget.data();
        if (!v.browser)
            continue;
        v.browser->removeEventFilter(this);
        shown.insert(v.browser->document());
        restoreView(v, true);
    }
    for (const QPointer<QTextDocument>& doc : qAsConst(m_retired)) {
        if (doc && !shown.contains(doc.data())) {
            layoutformat::LayoutEditScope editing;
            layoutdoc::giveBack(doc.data());
        }
    }
}

bool ChatLayout::isMutating()
{
    return layoutformat::mutating();
}

layoutart::Mode ChatLayout::mode() const
{
    return m_mode;
}

bool ChatLayout::hasWork(QTextBrowser* browser) const
{
    if (m_mode == layoutart::Mode::Classic)
        return false;
    const auto it = m_views.constFind(browser);
    if (it == m_views.constEnd())
        return false;
    return it->historyNext >= 0 || !it->dirty.isEmpty() || !it->restyle.isEmpty() || it->pendingWidth != 0;
}

ChatLayout::View* ChatLayout::viewFor(QTextBrowser* browser)
{
    auto it = m_views.find(browser);
    return it == m_views.end() ? nullptr : &it.value();
}

ChatLayout::View* ChatLayout::viewForViewport(QObject* viewport)
{
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser && it->browser->viewport() == viewport)
            return &it.value();
    }
    return nullptr;
}

int ChatLayout::indentFor(QTextBrowser* browser) const
{
    if (m_mode == Mode::Classic)
        return 0;
    auto it = m_views.constFind(browser);
    if (it != m_views.constEnd() && it->env.tokens.G > 0)
        return m_mode == Mode::Compact ? it->env.tokens.L : it->env.tokens.G;
    const layoutart::Tokens t = layoutart::tokensFor(m_mode, browser ? browser->document()->defaultFont() : QFont(), false, Settings::instance().chatBubbles);
    return t.indent();
}

ActionBar* ChatLayout::bar() const
{
    return m_bar.data();
}

QVector<QColor> ChatLayout::bubbleSurfaces(QTextBrowser* browser) const
{
    const auto it = m_views.constFind(browser);
    if (it == m_views.constEnd() || m_mode != Mode::Cozy || !it->env.tokens.bubbles || it->styleKey.isEmpty())
        return {};
    return layoutart::bubbleSurfaces(it->env.colors);
}

int ChatLayout::bubbleRightFor(QTextBrowser* browser) const
{
    const auto it = m_views.constFind(browser);
    if (it == m_views.constEnd() || m_mode != Mode::Cozy || !it->env.tokens.bubbles)
        return 0;
    return it->env.tokens.bubbleRight;
}

bool ChatLayout::overlayMode(QTextBrowser* browser) const
{
    auto it = m_views.constFind(browser);
    return it != m_views.constEnd() && it->overlay;
}

void ChatLayout::attach(QTextBrowser* browser)
{
    if (!browser || m_views.contains(browser))
        return;
    View v;
    v.browser  = browser;
    v.document = browser->document();
    m_views.insert(browser, v);
    View& view = m_views[browser];
    connect(browser, &QObject::destroyed, this, [this, browser] {
        if (m_barIn == browser)
            hideBar(false);
        m_views.remove(browser);
    });
    browser->installEventFilter(this); // keyboard context menus
    const QPointer<QTextBrowser> guard(browser);
    connect(browser->verticalScrollBar(), &QScrollBar::valueChanged, this, [this, guard] {
        View* v = guard ? viewFor(guard.data()) : nullptr;
        if (!v)
            return;
        if (v->overlayWidget)
            v->overlayWidget->setGeometry(guard->viewport()->rect()); // QWidget::scroll moved it
        // The chat moved under a still pointer: its row is found again (after QTextBrowser's own handling).
        QTimer::singleShot(0, this, [this, guard] {
            View* w = guard ? viewFor(guard.data()) : nullptr;
            if (w && guard->viewport()->underMouse())
                updateHover(*w, guard->viewport()->mapFromGlobal(QCursor::pos()), false);
            else if (w && w->hover >= 0 && !(m_bar && m_bar->underMouse()))
                clearHover(*w);
        });
    });
    watch(view);
    reset(view);
    schedule(0);
}

void ChatLayout::documentSwapped(QTextBrowser* browser)
{
    View* v = viewFor(browser);
    if (!v || v->document == browser->document())
        return;
    // TeamSpeak may show the old document again later: given back on unload (and its pictures dropped).
    if (v->document) {
        disconnect(v->document.data(), &QTextDocument::contentsChange, this, nullptr);
        if (!m_retired.contains(v->document))
            m_retired.append(v->document);
    }
    m_retired.removeAll(QPointer<QTextDocument>());
    m_retired.removeAll(QPointer<QTextDocument>(browser->document()));
    v->document = browser->document();
    if (m_barIn == browser)
        hideBar(false);
    watch(*v);
    reset(*v);
    schedule(0);
}

void ChatLayout::reset(View& v)
{
    v.tagEpoch.clear();
    v.tagBlock.clear();
    v.arrivedByTag.clear();
    v.arrivals.clear();
    v.burst.clear();
    v.dirty.clear();
    v.restyle.clear();
    v.fitDirty.clear(); // 2.3.1
    v.ownMargin = -1;
    v.rendered.clear();
    v.dates.clear();
    v.datesValid = false;
    v.datesFrom  = INT_MAX;
    v.hover      = -1;
    v.linkRects.clear();
    v.styleKey.clear();
    v.statsValid = false;
    ++v.epoch;
    v.historyNext = v.document ? v.document->blockCount() - 1 : -1;
    v.blocksSeen  = v.document ? v.document->blockCount() : 0;
}

void ChatLayout::dropFirst(View& v, int dropped)
{
    // Block numbers of what is left: n becomes n - dropped; what pointed into the lines that went is gone.
    const auto moved = [dropped](int n) { return n < 0 ? n : (n >= dropped ? n - dropped : -1); };
    for (auto it = v.tagBlock.begin(); it != v.tagBlock.end();) {
        const int n = moved(it.value());
        if (n < 0) {
            it = v.tagBlock.erase(it);
        } else {
            it.value() = n;
            ++it;
        }
    }
    QSet<int> restyle;
    for (const int n : qAsConst(v.restyle)) {
        if (moved(n) >= 0)
            restyle.insert(moved(n));
    }
    v.restyle = restyle;
    QSet<int> fit; // 2.3.1
    for (const int n : qAsConst(v.fitDirty)) {
        if (moved(n) >= 0)
            fit.insert(moved(n));
    }
    v.fitDirty = fit;
    // The days of the lines left stay theirs (the day line above them may have gone with the first lines).
    if (v.datesValid && dropped <= v.dates.size()) {
        v.dates.remove(0, dropped);
        if (v.datesFrom != INT_MAX)
            v.datesFrom = qMax(0, v.datesFrom - dropped);
    } else {
        v.datesValid = false;
    }
    // Arrivals in the lines that went now point at the first line left.
    while (!v.arrivals.isEmpty() && v.arrivals.first().first.blockNumber() == 0)
        v.arrivals.removeFirst();
    if (v.historyNext >= 0)
        v.historyNext = moved(v.historyNext);
    v.hover           = moved(v.hover);
    if (v.hover < 0)
        v.hoverSlot = QRect();
    v.chipHover       = moved(v.chipHover);
    v.replyPressBlock = moved(v.replyPressBlock);
    if (v.replyPressBlock < 0)
        v.replyPressed = false;
    if (m_barIn == v.browser && m_barBlock >= 0) {
        m_barBlock = moved(m_barBlock);
        if (m_barBlock < 0)
            hideBar(false);
    }
    v.renderedShown = {-1, -1};
}

void ChatLayout::watch(View& view)
{
    QTextDocument* doc = view.document;
    if (!doc)
        return;
    const QPointer<QTextBrowser> browser = view.browser;
    connect(doc, &QTextDocument::contentsChange, this, [this, doc, browser](int position, int removed, int added) {
        View* v = browser ? viewFor(browser.data()) : nullptr;
        if (!v || v->document != doc)
            return;
        // Blocks are only added or removed by TeamSpeak (no module of ours does): how many went since.
        const int blocks  = doc->blockCount();
        const int dropped = v->blocksSeen - blocks;
        v->blocksSeen     = blocks;
        if (layoutformat::layoutEditingFlag())
            return; // our own edits
        if (layoutformat::mutating() || ChatEmoji::isMutating() || m_chat->m_mutating) {
            // 2.7 dark mode mapped the colours of TeamSpeak's lines we keep (review fix): the usual nickname and link
            // colours are read again on the next step (a chat it recoloured after our last step would keep them).
            if (v->statsValid && v->statKept != darkchat::keptSerial())
                schedule(0);
            // Another module's (they tell us what we need). 2.3.1: what it changed in your messages on the right
            // (a preview, a reaction row, HD emoji) is measured again before TeamSpeak paints it.
            // (Every one: a relayout of all previews at once may touch hundreds; one left out would keep its old fit.)
            if (v->env.ownRight) {
                const int last = qMax(0, doc->characterCount() - 1);
                bool      any  = false;
                for (QTextBlock b = doc->findBlock(qBound(0, position, last)); b.isValid() && b.position() <= position + added; b = b.next()) {
                    if (layoutformat::isOwnRight(b)) {
                        v->fitDirty.insert(b.blockNumber());
                        any = true;
                    }
                }
                if (any && !m_quickPosted) {
                    m_quickPosted = true;
                    QMetaObject::invokeMethod(this, [this] { quickStep(); }, Qt::QueuedConnection);
                }
            }
            return;
        }
        if (removed > 0 && doc->characterCount() <= 1) {
            reset(*v); // TeamSpeak cleared the chat (its resources went with it)
            return;
        }
        const int end = qMax(0, doc->characterCount() - 1);
        if (removed > 0 && position <= 1 && dropped > 0) {
            // TeamSpeak's line limit (QTextDocument::maximumBlockCount): the first lines went, with every new
            // line once the chat is full. What we keep by block number moves down with the rest.
            dropFirst(*v, dropped);
        } else {
            // Days: lines appended at the end are read on their own; anything else reads every line again.
            if (removed == 0 && added > 0 && position + added >= end - 1)
                v->datesFrom = qMin(v->datesFrom, doc->findBlock(qBound(0, position, end)).blockNumber());
            else
                v->datesValid = false;
            if (removed > 0 && position <= 1) {
                // Lines dropped at the top, but not as whole blocks: block numbers may have moved.
                v->tagBlock.clear();
                v->restyle.clear();
            }
        }
        const int last = qMax(0, doc->characterCount() - 1);
        QTextCursor from(doc);
        from.setPosition(qBound(0, position, last));
        from.setKeepPositionOnInsert(true);
        QTextCursor to(doc);
        to.setPosition(qBound(0, position + added, last));
        if (v->dirty.size() > 64)
            v->historyNext = doc->blockCount() - 1; // a lot at once: everything again (what is done is skipped)
        else
            v->dirty.append({from, to});
        // Appended at the end while we watch: when it came (grouping without timestamps, "today"). Counted once
        // this turn of the event loop is over (settleBurst): TeamSpeak's history comes many lines in one go,
        // also when a reconnect fills the cleared chat again one line at a time.
        if (added > 0 && position + added >= last - 1 && v->burst.size() <= kMaxBurst) {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            for (QTextBlock b = doc->findBlock(qBound(0, position, last)); b.isValid() && v->burst.size() <= kMaxBurst; b = b.next())
                v->burst.append({QTextCursor(b), now});
        }
        // Before TeamSpeak paints the new lines (its paint request is posted with a low priority).
        if (!m_quickPosted) {
            m_quickPosted = true;
            QMetaObject::invokeMethod(this, [this] { quickStep(); }, Qt::QueuedConnection);
        }
    });
}

// ============================================================================================
// Settings and the environment
// ============================================================================================

void ChatLayout::settingsChanged()
{
    const Settings& s     = Settings::instance();
    const Mode      mode  = static_cast<Mode>(qBound(0, s.chatLayout, 2));
    const bool      group = s.chatGroupMessages;
    if (!s.chatHoverActions)
        hideBar(false);
    if (mode == m_mode && group == m_group) {
        for (auto it = m_views.begin(); it != m_views.end(); ++it) {
            if (it->browser)
                it->browser->viewport()->update();
        }
        schedule(0); // mentions or collapsed events switched: the style key tells, in steps
        return;
    }
    // A switch gives everything back, then the new look comes in steps (the screen first).
    hideBar(false);
    m_mode  = mode;
    m_group = group;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        View& v = it.value();
        if (!v.browser)
            continue;
        restoreView(v, false);
        if (v.overlayWidget)
            delete v.overlayWidget.data();
        v.overlay = false;
        v.checked = false;
        // The lines that arrived while we watched keep their day ("Today at 12:42") across the switch: it is
        // the same document, so their cursors still point at them.
        QVector<QPair<QTextCursor, qint64>> arrivals;
        if (v.document && v.document == v.browser->document()) {
            settleBurst(v);
            arrivals.swap(v.arrivals);
        }
        reset(v);
        v.arrivals = arrivals;
    }
    schedule(0);
}

void ChatLayout::themeChanged()
{
    if (m_mode == Mode::Classic)
        return; // its environment isn't used (no bubbles under the cards)
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser && it->document == it->browser->document())
            refreshEnv(it.value());
    }
    schedule(0); // the restyle: the screen first, before the paint
}

layoutdoc::Env ChatLayout::envFor(View& v) const
{
    layoutdoc::Env env;
    QTextBrowser*  b   = v.browser;
    QTextDocument* doc = b->document();
    const PreviewStyle style = m_chat->styleFor(b);
    env.mode   = m_mode;
    env.group  = m_group;
    env.tag    = m_tag;
    env.today  = QDate::currentDate();
    env.dpr    = b->devicePixelRatioF();
    // What the chat's lines say about the skin (the usual nickname and link colours, AM/PM): read from a few
    // hundred blocks, so only now and then (every step would cost milliseconds).
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // 2.7 dark mode: turning it on or off recolours the chat's own links and names: they are read again, also when it
    // mapped the colours the layout keeps of TeamSpeak's lines (a hidden chat a turn or more after the toggle).
    const QColor themeAccent = m_chat->chatColorsOf(b).themeAccent;
    if (v.statsValid && (v.statAccent != themeAccent || v.statDark != style.dark || v.statKept != darkchat::keptSerial()))
        v.statsValid = false;
    if (!v.statsValid || (doc->blockCount() != v.statsBlocks && now - v.statsMs > 2000)) {
        v.statNick    = layoutdoc::usualNickColor(doc);
        v.statLink    = layoutdoc::usualLinkColor(doc);
        v.statAmPm    = layoutdoc::usesAmPm(doc);
        v.statsValid  = true;
        v.statsBlocks = doc->blockCount();
        v.statsMs     = now;
        v.statAccent  = themeAccent;
        v.statDark    = style.dark;
        v.statKept    = darkchat::keptSerial();
    }
    // 2.3 chat-visuals: message bubbles (Cozy)
    env.tokens = layoutart::tokensFor(m_mode == Mode::Classic ? Mode::Cozy : m_mode, doc->defaultFont(), v.statAmPm, m_mode == Mode::Cozy && Settings::instance().chatBubbles);
    // 2.7 F6: the chat's effective background, text and link (styleFor, chatcolors), consistent with style.dark.
    QColor base = style.base.isValid() ? style.base : b->viewport()->palette().color(QPalette::Base);
    if (!style.base.isValid() && (base.lightness() < 128) != style.dark)
        base = QColor(); // a style sheet colours the chat: the theme's default
    const QColor link = v.statLink;
    env.colors        = layoutart::colorsFor(style.dark, base, style.text.isValid() ? style.text : b->palette().color(QPalette::Text),
                                             link.isValid() ? link : (style.link.isValid() ? style.link : b->palette().color(QPalette::Link)),
                                             themeAccent); // 2.7 dark mode: its accent
    const int margin  = static_cast<int>(2 * doc->documentMargin());
    env.contentWidth  = qMax(120, m_chat->previewAreaWidth(b) - margin);
    env.usualNickColor = v.statNick;
    // Mentions (P2): a shown chat belongs to the current server tab; what it learned there stays with it.
    env.mentions = Settings::instance().chatMentions;
    learnOwn(v);
    if (b->isVisible()) {
        const uint64 sch = ts3::currentConnection();
        if (sch && ts3::isConnected(sch)) {
            const QString server = ts3::serverUid(sch);
            if (!server.isEmpty() && server.size() <= 128)
                v.serverUid = server;
        }
    }
    env.ownNick                  = v.ownNick;
    env.ownUid                   = v.ownUid;
    env.collapse                 = Settings::instance().chatCollapseEvents;
    // 2.3.1: your messages on the right (Cozy with bubbles)
    env.ownRight = m_mode == Mode::Cozy && env.tokens.bubbles && Settings::instance().chatOwnRight;
    env.expandedRuns             = v.expandedRuns;
    const QPointer<QTextBrowser> guard(b);
    ChatIntegration*             chat = m_chat;
    env.replyHeader                   = [chat, guard](int block, replyart::Header* header) {
        return guard && chat->m_replies && chat->m_replies->replyHeader(guard.data(), block, header);
    };
    return env;
}

QString ChatLayout::styleKeyOf(const layoutdoc::Env& env) const
{
    const layoutart::Colors& c = env.colors;
    return QStringList{QString::number(static_cast<int>(env.mode)), QString::number(env.group), env.tokens.body.toString(), QString::number(env.tokens.ampm),
                       c.base.name(), c.text.name(), c.link.name(), QString::number(c.dark), QString::number(env.dpr), QString::number(env.contentWidth),
                       env.today.toString(Qt::ISODate), QString::number(env.mentions), env.ownNick, env.ownUid, QString::number(env.collapse),
                       QString::number(env.tokens.bubbles), QString::number(env.ownRight), // 2.3 chat-visuals; 2.3.1
                       c.accent.name()} // 2.7 dark mode: its accent
        .join(QLatin1Char('|'));
}

void ChatLayout::refreshEnv(View& v, bool widthNow)
{
    if (!v.browser)
        return;
    layoutdoc::Env env = envFor(v);
    const QString  key = styleKeyOf(env);
    if (key == v.styleKey)
        return;
    if (widthNow)
        v.pendingWidth = 0;
    if (!v.styleKey.isEmpty() && !widthNow) {
        // Only the width: applied once resizing pauses (a drag of the window's edge would restyle each pixel).
        layoutdoc::Env same = env;
        same.contentWidth   = v.env.contentWidth;
        if (styleKeyOf(same) == v.styleKey) {
            if (v.pendingWidth != env.contentWidth) {
                v.pendingWidth = env.contentWidth;
                m_resize->start();
            }
            return;
        }
    }
    v.env      = env;
    v.styleKey = key;
    ++v.renderStamp;
    // 2.3: the previews' cards and rows follow the bubbles (on: no panels of their own; off: back again).
    // Nothing happens there when they look the same (ChatIntegration compares).
    m_chat->scheduleRelayout(v.browser);
    ++v.epoch; // everything again, in steps (the screen first)
    v.historyNext = v.document ? v.document->blockCount() - 1 : -1;
    v.datesValid  = false;
    if (m_bar && m_barIn == v.browser)
        m_bar->setLook(v.env.colors, m_mode == Mode::Compact);
}

QDate ChatLayout::dateFor(View& v, int n)
{
    if (!v.datesValid) {
        v.dates      = layoutdoc::datesOf(v.document, v.env.today);
        v.datesValid = true;
        v.datesFrom  = INT_MAX;
    } else if (v.datesFrom < v.dates.size() || v.dates.size() != v.document->blockCount()) {
        layoutdoc::extendDates(v.document, v.env.today, &v.dates, qMin(v.datesFrom, v.dates.size())); // only the new lines
        v.datesFrom = INT_MAX;
    }
    QDate d = n >= 0 && n < v.dates.size() ? v.dates.at(n) : QDate();
    if (!d.isValid()) {
        // Before any day line: today for lines that arrived while we watched.
        const QTextBlock b   = v.document->findBlockByNumber(n);
        const qint64     ms  = arrivedFor(v, n, b.blockFormat().intProperty(layoutformat::kBlockTag));
        if (ms > 0)
            d = QDateTime::fromMSecsSinceEpoch(ms).date();
    }
    return d;
}

void ChatLayout::settleBurst(View& v)
{
    if (v.burst.isEmpty())
        return;
    QVector<QPair<QTextCursor, qint64>> burst;
    burst.swap(v.burst);
    if (burst.size() > kMaxBurst)
        return; // history being loaded
    QVector<QTextBlock> lines;
    lines.reserve(burst.size());
    for (const auto& entry : qAsConst(burst))
        lines.append(entry.first.block());
    const qint64 when = burst.first().second;
    for (const int n : layoutdoc::arrivedNow(lines, QTime::currentTime().msecsSinceStartOfDay() / 1000)) {
        const QTextBlock b = v.document ? v.document->findBlockByNumber(n) : QTextBlock();
        if (b.isValid())
            v.arrivals.append({QTextCursor(b), when});
    }
    while (v.arrivals.size() > kMaxArrivals)
        v.arrivals.removeFirst();
}

qint64 ChatLayout::arrivedFor(View& v, int n, int tag)
{
    settleBurst(v); // the lines of a turn that is over
    if (tag > 0) {
        const auto it = v.arrivedByTag.constFind(tag);
        if (it != v.arrivedByTag.constEnd())
            return it.value();
    }
    // Arrivals are appended at the document's end, so their blocks only grow along the list: a binary search
    // (a lookup per block for every line of a long history otherwise walks all 512).
    int lo = 0;
    int hi = v.arrivals.size();
    while (lo < hi) {
        const int mid = lo + (hi - lo) / 2;
        if (v.arrivals.at(mid).first.blockNumber() <= n)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo > 0 && v.arrivals.at(lo - 1).first.blockNumber() == n)
        return v.arrivals.at(lo - 1).second; // the newest for n
    return 0;
}

// ============================================================================================
// The steps
// ============================================================================================

void ChatLayout::schedule(int delayMs)
{
    if (!m_timer->isActive() || delayMs < m_timer->remainingTime())
        m_timer->start(delayMs);
}

void ChatLayout::quickStep()
{
    m_quickPosted = false;
    step();
}

bool ChatLayout::zoomReaderThere(const View& v) const
{
    const chatscroll::ReaderPlace& place = v.zoomReader;
    if (!v.browser || place.bottom || place.cursor.isNull() || place.cursor.document() != v.browser->document())
        return false;
    const qreal y = chatscroll::readerY(v.browser->document(), place);
    return y >= 0 && qAbs(v.browser->verticalScrollBar()->value() - y - place.offset) <= 1.0;
}

void ChatLayout::restoreZoomReader(View& v)
{
    QTextBrowser* browser = v.browser;
    // During the zoom's gesture (its scale pass pending) without laying the whole chat out (a wheel notch each: that pass
    // lays it out once at its end, keeping this place); after it, with the range synced. Review fix: a zoom in puts the
    // reader below the range Qt has taken so far (its layout of the new font reports the laid-out part as it goes, and the
    // reader's message is laid out up to there): the range reaches the reader's line now, not by laying out the rest of the
    // chat at every notch (Qt's own range follows as its layout goes on, and the settle's full restore syncs it).
    if (m_chat->zoomPending(browser)) {
        const qreal y = chatscroll::readerTarget(browser->document(), v.zoomReader);
        if (y >= 0) {
            QScrollBar* bar = browser->verticalScrollBar();
            if (qRound(y) > bar->maximum())
                bar->setMaximum(qRound(y));
            bar->setValue(qRound(y));
        }
    } else {
        chatscroll::restoreReader(browser, v.zoomReader);
    }
    m_chat->zoomRestyled(browser);
}

void ChatLayout::afterScan(QTextBrowser* browser)
{
    View* v = viewFor(browser);
    if (!v)
        return;
    ++v->renderStamp; // reply lines and previews may have changed what heads show
    QElapsedTimer clock;
    clock.start();
    if (stepView(*v, kStepMs, false))
        schedule(kStepEveryMs);
}

bool ChatLayout::styleNow(QTextBrowser* browser)
{
    View* v = viewFor(browser);
    if (!v || !v->browser || v->document != browser->document())
        return false;
    const QString before = v->styleKey;
    refreshEnv(*v, true);
    if (v->styleKey == before)
        return false;
    // The screen first, bottom up, then what the budget leaves (stepView's order); the rest in the usual steps.
    if (stepView(*v, kStepMs, false))
        schedule(kStepEveryMs);
    return true;
}

void ChatLayout::processNow(QTextBrowser* browser)
{
    View* v = viewFor(browser);
    if (!v)
        return;
    while (stepView(*v, -1, true)) {
    }
}

void ChatLayout::step()
{
    QElapsedTimer clock;
    clock.start();
    QVector<View*> order;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        settleBurst(it.value()); // every chat, in any look: the lines of the turn that is over
        if (it->browser)
            order.append(&it.value());
    }
    // Chats on screen first.
    std::stable_sort(order.begin(), order.end(), [](const View* a, const View* b) { return a->browser->isVisible() && !b->browser->isVisible(); });
    bool more = false;
    for (View* v : qAsConst(order)) {
        const qint64 left = kStepMs - clock.elapsed();
        if (left <= 0) {
            more = true;
            break;
        }
        more = stepView(*v, left, false) || more;
    }
    if (more)
        schedule(kStepEveryMs);
}

bool ChatLayout::isCopy(View& v, const QTextBlock& block) const
{
    const int tag = block.blockFormat().intProperty(layoutformat::kBlockTag);
    if (tag <= 0)
        return false;
    const QTextBlock previous = block.previous();
    if (previous.isValid() && previous.blockFormat().intProperty(layoutformat::kBlockTag) == tag)
        return true; // TeamSpeak appended it after a block of ours and copied that one's format
    const auto it = v.tagBlock.constFind(tag);
    if (it != v.tagBlock.constEnd() && it.value() != block.blockNumber() && it.value() < block.blockNumber()) {
        const QTextBlock other = v.document->findBlockByNumber(it.value());
        if (other.isValid() && other.blockFormat().intProperty(layoutformat::kBlockTag) == tag)
            return true;
    }
    return false;
}

bool ChatLayout::needsWork(View& v, int n) const
{
    const QTextBlock b = v.document->findBlockByNumber(n);
    if (!b.isValid())
        return false;
    const int tag = b.blockFormat().intProperty(layoutformat::kBlockTag);
    if (tag <= 0)
        return true; // not ours yet (or a format TeamSpeak copied from ours)
    if (v.tagEpoch.value(tag, -1) != v.epoch)
        return true; // styled for another look
    return isCopy(v, b);
}

bool ChatLayout::processBlock(View& v, int n)
{
    QTextDocument* doc = v.document;
    QTextBlock     b   = doc->findBlockByNumber(n);
    if (!b.isValid())
        return false;
    bool changed = false;
    int  tag     = b.blockFormat().intProperty(layoutformat::kBlockTag);
    if (tag > 0 && isCopy(v, b)) {
        changed = layoutdoc::sanitize(doc, n) || changed; // TeamSpeak's line with our block's format
        tag     = 0;
    } else if (layoutdoc::hasOurs(b)) {
        changed = layoutdoc::unstyle(doc, n) || changed; // ours, for another look (or an earlier instance's)
        if (layoutdoc::hasOurs(doc->findBlockByNumber(n)))
            changed = layoutdoc::sanitize(doc, n) || changed;
    }
    b                         = doc->findBlockByNumber(n);
    const layoutdoc::Row row  = layoutdoc::read(b);
    if (row.type == RowType::Unknown || row.styled)
        return changed;
    if (tag <= 0 || v.tagEpoch.contains(tag) == false) {
        if (tag <= 0)
            tag = v.nextTag++;
    }
    // The previous visible block: grouping, margins.
    layoutdoc::Neighbour previous;
    for (QTextBlock p = b.previous(); p.isValid(); p = p.previous()) {
        if (!p.isVisible())
            continue;
        previous.row     = layoutdoc::read(p);
        previous.valid   = true;
        previous.arrived = arrivedFor(v, p.blockNumber(), p.blockFormat().intProperty(layoutformat::kBlockTag));
        break;
    }
    const QDate           date    = dateFor(v, n);
    const qint64          arrived = arrivedFor(v, n, tag);
    const layoutdoc::Plan plan    = layoutdoc::plan(v.env, b, row, previous, date, arrived, tag);
    if (!layoutdoc::apply(doc, n, plan, v.env))
        return changed;
    v.tagEpoch.insert(tag, v.epoch);
    v.tagBlock.insert(tag, n);
    if (arrived > 0)
        v.arrivedByTag.insert(tag, arrived);
    if (!plan.name.isEmpty())
        v.rendered.remove(plan.name);
    if (row.reply)
        v.repliesTouched = true;
    return true;
}

QPair<int, int> ChatLayout::blocksShown(QTextBrowser* browser, qreal margin) const
{
    QTextDocument*               doc    = browser->document();
    QAbstractTextDocumentLayout* layout = doc->documentLayout();
    const qreal                  y      = browser->verticalScrollBar()->value();
    const qreal                  height = browser->viewport()->height();
    const int                    from   = layout->hitTest(QPointF(0, qMax(0.0, y - margin * height)), Qt::FuzzyHit);
    const int                    to     = layout->hitTest(QPointF(browser->viewport()->width(), y + height + margin * height), Qt::FuzzyHit);
    return {from < 0 ? 0 : doc->findBlock(from).blockNumber(), to < 0 ? doc->blockCount() - 1 : doc->findBlock(to).blockNumber()};
}

bool ChatLayout::stepView(View& v, qint64 budgetMs, bool all)
{
    QTextBrowser* browser = v.browser;
    if (!browser)
        return false;
    QTextDocument* doc = browser->document();
    if (v.document != doc) {
        documentSwapped(browser);
        return true;
    }
    settleBurst(v);
    if (m_mode == Mode::Classic) {
        if (v.historyNext >= 0 || !v.dirty.isEmpty() || !v.restyle.isEmpty()) {
            v.historyNext = -1;
            v.dirty.clear();
            v.restyle.clear();
            restoreView(v, false);
        }
        return false;
    }
    refreshEnv(v);
    // Review fix (2.7.3, M1): while a zoom's scale pass is pending the rest of the restyle for the new font waits (4.); a
    // step with nothing else to do (the whole screen restyled for this look at this place, nothing asked for or changed)
    // does nothing at all: it asked the layout what is on screen every 16 ms through the gesture.
    const bool waitForZoom = v.historyNext >= 0 && m_chat->zoomPending(browser);
    if (waitForZoom && !v.zoomFresh && v.restyle.isEmpty() && v.dirty.isEmpty() && v.zoomWaitEpoch == v.epoch
        && v.zoomWaitValue == browser->verticalScrollBar()->value() && v.zoomWaitSize == browser->viewport()->size())
        return true;
    const int count = doc->blockCount();
    const int floor = qMax(0, count - replydoc::kMaxBlocks);

    QElapsedTimer clock;
    clock.start();
    const auto timeLeft = [&] { return all || budgetMs < 0 || clock.elapsed() < budgetMs; };

    // 2.7.3 (M1): a zoomed shown chat keeps its reader's line through the restyle for the new font (the new look rewraps
    // the reader's message, which the anchor below, a share of a block, follows only to a few pixels), while the reader
    // is where the zoom put it: the first step after the zoom always (the zoom itself moved the text).
    bool keepReader = false;
    if (v.zoomKeep) {
        v.zoomKeep = browser->isVisible() && (v.zoomFresh || zoomReaderThere(v));
        keepReader = v.zoomKeep;
    }
    const bool zoomFresh = std::exchange(v.zoomFresh, false) && keepReader;

    bool changed = false;
    // Review fix (2.7.3, M1): while a zoom's scale pass is pending the room under the chat's last line (8.) comes first,
    // while the chat is still to be laid out for the new font anyway: a new end gap is a new frame format, for which Qt
    // lays the whole chat out again (after the query below, or after the pass: the whole chat in one turn).
    if (waitForZoom) {
        layoutformat::LayoutEditScope editing;
        if (layoutdoc::applyEndGap(doc, v.env))
            changed = true;
    }

    // What is on screen (a layout query: before the edits).
    const QPair<int, int> shown  = browser->isVisible() ? blocksShown(browser, 0.0) : QPair<int, int>(-1, -2);
    const chatscroll::Place anchor = chatscroll::capture(browser);

    bool         more       = false;
    bool         screenDone = false;
    QVector<int> styled; // blocks this step styled: their runs of events are planned again
    {
        layoutformat::LayoutEditScope editing; // 2.3.1: ours (not another module's)
        QTextCursor                 batch(doc);
        batch.beginEditBlock();
        const auto run = [&](int n) {
            if (n < floor || n >= count)
                return;
            if (needsWork(v, n) && processBlock(v, n)) {
                changed = true;
                styled.append(n);
            }
        };
        // 1. what other modules asked for
        if (!v.restyle.isEmpty()) {
            QList<int> asked = v.restyle.values();
            std::sort(asked.begin(), asked.end(), std::greater<int>());
            v.restyle.clear();
            for (int i = 0; i < asked.size(); ++i) {
                if (!timeLeft()) {
                    for (int k = i; k < asked.size(); ++k)
                        v.restyle.insert(asked.at(k));
                    break;
                }
                const QTextBlock b = doc->findBlockByNumber(asked.at(i));
                if (b.isValid())
                    v.tagEpoch.remove(b.blockFormat().intProperty(layoutformat::kBlockTag)); // again, whatever it is now
                run(asked.at(i));
            }
        }
        // 2. the screen, bottom up. Review fix (2.7.3, M1): while a zoom's scale pass is pending, all of it in this step,
        // which has laid the chat out down to the screen's bottom for the new font (the query above): a screen left for the
        // next step was restyled after Qt's own layout had gone on in larger steps, and that step's reader restore made it
        // lay out up to 150 ms of the chat in one turn (Compact, a 1000-line chat, zooming in).
        int screenNext = shown.second;
        for (; screenNext >= shown.first && screenNext >= 0 && (waitForZoom || timeLeft()); --screenNext)
            run(screenNext);
        screenDone = screenNext < shown.first || screenNext < 0;
        // 3. what TeamSpeak changed, newest first
        while (!v.dirty.isEmpty() && timeLeft()) {
            QPair<QTextCursor, QTextCursor>& range = v.dirty.last();
            const int                        first = range.first.block().blockNumber();
            int                              n     = range.second.block().blockNumber();
            for (; n >= first && timeLeft(); --n)
                run(n);
            if (n < first) {
                v.dirty.removeLast();
            } else {
                QTextBlock at = doc->findBlockByNumber(n);
                range.second.setPosition(at.position());
            }
        }
        // 4. the history, backwards. Review fix (2.7.3, M1): not while a zoom's scale pass is pending on the chat (the gesture
        // and the 150 ms after it): Qt lays a chat out for a new font in steps of its own, and a restyled block below what
        // it has laid out made it lay out everything up to there at once (the history starts at the end: the whole chat,
        // at each wheel notch and once more after it, 65-350 ms in a 1000-line chat). The screen is restyled at once (2.),
        // the rest once the zoom's pass has laid the chat out.
        while (!waitForZoom && v.historyNext >= floor && v.historyNext >= 0 && timeLeft())
            run(v.historyNext--);
        if (v.historyNext < floor)
            v.historyNext = -1;
        // 5. collapsed runs of events (P2) around what was styled
        if (!styled.isEmpty() && v.env.collapse)
            collapseRuns(v, styled, floor);
        batch.endEditBlock(); // TeamSpeak's view hears of it (contentsChange) while we are still mutating
        // 6. 2.3.1: your messages on the right keep their right edge when the chat's own width changed under the same
        // look (its scroll bar came or went: the look's width is the one with the bar), before they are measured. A
        // resize restyles once it pauses, and a restyle under way gives each of them its margin itself.
        if (v.env.ownRight && v.pendingWidth == 0 && v.historyNext < 0) {
            const qreal margin = layoutdoc::ownRightMargin(doc, v.env, true);
            if (qAbs(margin - v.ownMargin) > 0.01) {
                v.ownMargin = margin;
                if (layoutdoc::alignOwnRight(doc, v.env) > 0)
                    changed = true;
            }
        }
        // 7. 2.3.1: your messages on the right get their place (from their laid-out lines: after the edit), and
        // those another module changed are measured again; the blocks under them get room for a time row.
        if (!styled.isEmpty() || !v.fitDirty.isEmpty()) {
            QSet<int> refit;
            refit.swap(v.fitDirty);
            if (layoutdoc::settle(doc, styled, v.env, refit) > 0)
                changed = true;
        }
        // 8. 2.3.1: room under the chat's last line (and a little over its first); while a zoom's pass is pending, first
        // (above).
        if (!waitForZoom && layoutdoc::applyEndGap(doc, v.env))
            changed = true;
    }
    more = !v.restyle.isEmpty() || !v.dirty.isEmpty() || v.historyNext >= 0;
    if (keepReader && (changed || zoomFresh))
        restoreZoomReader(v);
    if (!more)
        v.zoomKeep = false; // the restyle for the new font is done (its reader is kept for the next zoom)
    if (changed) {
        ++v.renderStamp;
        if (!keepReader)
            chatscroll::restore(browser, anchor);
        emit documentEdited(browser);
        if (v.repliesTouched && m_chat->m_replies) {
            v.repliesTouched = false;
            m_chat->m_replies->layoutChanged(browser); // reply lines: sizes for the new look, at once
        }
        if (v.hover >= 0)
            v.hoverSlot = slotOf(v, v.hover);
        browser->viewport()->update();
        if (m_barIn == browser && m_bar && m_bar->showing())
            placeBar(v);
        printIntro(browser);
    }
    v.zoomWaitEpoch = waitForZoom && screenDone ? v.epoch : -1;
    v.zoomWaitValue = browser->verticalScrollBar()->value();
    v.zoomWaitSize  = browser->viewport()->size();
    return more;
}

void ChatLayout::restoreView(View& v, bool dropPictures)
{
    QTextBrowser* browser = v.browser;
    if (!browser)
        return;
    QTextDocument* doc = browser->document();
    const chatscroll::Place a = chatscroll::capture(browser);
    int            done = 0;
    {
        layoutformat::LayoutEditScope editing; // 2.3.1: ours (not another module's)
        QStringList                 names;
        // 2.3.1: the chat's room at its ends goes too (restoreAll, in its one edit: a margin of the root frame lays
        // the whole chat out again).
        done = layoutdoc::hasEndGap(doc) ? 1 : 0;
        done += layoutdoc::restoreAll(doc, &names);
        for (auto it = v.rendered.constBegin(); it != v.rendered.constEnd(); ++it)
            names.append(it.key());
        for (const QString& name : qAsConst(names))
            doc->addResource(QTextDocument::ImageResource, QUrl(name), dropPictures ? QVariant() : QVariant(layoutdoc::blankPicture()));
    }
    v.rendered.clear();
    v.tagEpoch.clear();
    ++v.renderStamp;
    if (done > 0) {
        chatscroll::restore(browser, a);
        emit documentEdited(browser);
        if (m_chat->m_replies)
            m_chat->m_replies->layoutChanged(browser);
        browser->viewport()->update();
    }
}

void ChatLayout::unstyle(QTextBrowser* browser, int block)
{
    View* v = viewFor(browser);
    if (!v || v->document != browser->document())
        return;
    layoutformat::LayoutEditScope editing; // 2.3.1: ours (not another module's)
    QTextDocument*              doc = browser->document();
    const QTextBlock            b   = doc->findBlockByNumber(block);
    if (!b.isValid() || !layoutdoc::hasOurs(b))
        return;
    v->tagEpoch.remove(b.blockFormat().intProperty(layoutformat::kBlockTag));
    layoutdoc::unstyle(doc, block);
    if (layoutdoc::hasOurs(doc->findBlockByNumber(block)))
        layoutdoc::sanitize(doc, block);
}

// Mentions (P2): a shown chat belongs to the current server tab; what it learned there stays with it.
void ChatLayout::learnOwn(View& v)
{
    if (!v.browser || !v.browser->isVisible())
        return;
    const uint64 sch = ts3::currentConnection();
    if (!sch || !ts3::isConnected(sch))
        return;
    char* nick = nullptr;
    if (ts3::funcs.getClientSelfVariableAsString && ts3::funcs.getClientSelfVariableAsString(sch, CLIENT_NICKNAME, &nick) == ERROR_ok) {
        const QString own = ts3::takeString(nick);
        if (!own.isEmpty() && own.size() <= 64) {
            v.ownNick = own;
            v.ownUid  = ts3::ownUid(sch);
        }
    }
}

QString ChatLayout::mentionNick(QTextBrowser* browser)
{
    View* v = viewFor(browser);
    if (!v || m_mode == Mode::Classic || !Settings::instance().chatMentions)
        return QString();
    if (v->ownNick.isEmpty())
        learnOwn(*v); // ChatAutoLink's first pass comes before the layout's first step
    return v->ownNick;
}

void ChatLayout::restyleSoon(QTextBrowser* browser, int block)
{
    View* v = viewFor(browser);
    if (!v)
        return;
    v->restyle.insert(block);
    schedule(0);
}

void ChatLayout::visibilityChanged(QTextBrowser* browser, const QSet<int>& blocks)
{
    View* v = viewFor(browser);
    if (!v || !v->document)
        return;
    for (const int n : blocks) {
        v->restyle.insert(n);
        for (QTextBlock b = v->document->findBlockByNumber(n).next(); b.isValid(); b = b.next()) {
            if (b.isVisible()) {
                v->restyle.insert(b.blockNumber()); // it may join the message before it now (or stop to)
                break;
            }
        }
    }
    schedule(0);
}

void ChatLayout::pendingChanged()
{
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser)
            it->browser->viewport()->update();
    }
}

// ============================================================================================
// Pictures and painting
// ============================================================================================

void ChatLayout::renderVisible(View& v)
{
    QTextBrowser* browser = v.browser;
    if (!browser || m_mode == Mode::Classic || v.document != browser->document())
        return;
    QTextDocument*        doc   = v.document;
    const QPair<int, int> shown = blocksShown(browser, 0.25);
    // Hover paints come often: nothing to do while neither the lines on screen nor what they show changed.
    if (v.renderedStamp == v.renderStamp && v.renderedShown == shown)
        return;
    QElapsedTimer clock;
    clock.start();
    bool drew       = false;
    bool left       = false;
    bool incomplete = false;
    for (int n = shown.first; n <= shown.second && n >= 0; ++n) {
        const QTextBlock b = doc->findBlockByNumber(n);
        if (!b.isVisible())
            continue;
        // Run chips (P2): "x3", "+5 more events", "Show fewer".
        if (b.blockFormat().boolProperty(layoutformat::kRunHead)) {
            for (const layoutdoc::ChipRef& chip : layoutdoc::chipsOf(b)) {
                const bool    hot = chip.toggle && v.chipHover == n;
                const QString sig = QString::fromLatin1("chip|%1|%2|%3|%4").arg(chip.text).arg(hot ? 1 : 0).arg(v.env.dpr).arg(v.env.colors.base.name());
                const auto    now = v.rendered.constFind(chip.name);
                if (now != v.rendered.constEnd() && now->signature == sig)
                    continue;
                doc->addResource(QTextDocument::ImageResource, QUrl(chip.name), QPixmap::fromImage(layoutdoc::chipPicture(chip.text, hot, v.env, nullptr)));
                v.rendered.insert(chip.name, {sig, b.blockFormat().intProperty(layoutformat::kBlockTag)});
                drew = true;
            }
        }
        const layoutformat::Lead lead = layoutformat::leadOf(b);
        if (!lead.styled || lead.kind == layoutformat::Continuation)
            continue;
        const QString name = lead.format.toImageFormat().name();
        layoutdoc::Look look;
        if (lead.kind == layoutformat::Head && n == v.replyPressBlock)
            look.replyPressed = v.replyPressed;
        if (lead.kind == layoutformat::Head && n == v.hover)
            look.replyHover = v.replyHover;
        if (lead.kind == layoutformat::Head && m_mode == Mode::Cozy && Settings::instance().chatAvatars) {
            const layoutdoc::Row row = layoutdoc::read(b); // avatars (P2): TeamSpeak's, else initials
            if (!layoutformat::isOwnRight(b))                 // (2.3.1: none on the right; a reply's small one only)
                look.avatar = avatarFor(v, row.uid, row.clientId);
            replyart::Header header;
            if (row.reply && v.env.replyHeader && v.env.replyHeader(n, &header))
                look.replyAvatar = avatarFor(v, header.uid);
        }
        const QDate   date = dateFor(v, n);
        const QString sig  = layoutdoc::signature(v.env, b, date, look);
        if (sig.isEmpty())
            continue;
        const auto now = v.rendered.constFind(name);
        if (now != v.rendered.constEnd() && now->signature == sig)
            continue;
        if (clock.elapsed() > kPaintBudgetMs) {
            left = true; // drawn with the next paint
            break;
        }
        emoji::takeTextFallbacks();
        const QImage image = layoutdoc::render(v.env, b, date, look, nullptr);
        if (image.isNull())
            continue;
        doc->addResource(QTextDocument::ImageResource, QUrl(name), QPixmap::fromImage(image));
        // Emoji in a name still on their way (emojitext.h): drawn again once they are there.
        const bool complete = emoji::takeTextFallbacks() == 0;
        v.rendered.insert(name, {complete ? sig : QString(), b.blockFormat().intProperty(layoutformat::kBlockTag)});
        incomplete = incomplete || !complete;
        drew       = true;
    }
    if (drew && v.rendered.size() > kMaxRendered)
        evict(v);
    if (!left && !incomplete) {
        v.renderedStamp = v.renderStamp;
        v.renderedShown = shown;
    }
    if (left) {
        // Posted to us (never to TeamSpeak's viewport): dropped with us at unload.
        QMetaObject::invokeMethod(
            this,
            [vp = QPointer<QWidget>(browser->viewport())] {
                if (vp)
                    vp->update();
            },
            Qt::QueuedConnection);
    }
}

void ChatLayout::evict(View& v)
{
    QTextBrowser* browser = v.browser;
    if (!browser)
        return;
    QTextDocument*        doc  = v.document;
    const QPair<int, int> keep = blocksShown(browser, 0.5);
    const QPixmap         blank = layoutdoc::blankPicture();
    for (auto it = v.rendered.begin(); it != v.rendered.end();) {
        const int  n    = v.tagBlock.value(it->tag, -1);
        const bool near = n >= keep.first && n <= keep.second;
        const bool same = n >= 0 && doc->findBlockByNumber(n).blockFormat().intProperty(layoutformat::kBlockTag) == it->tag;
        if (near || !same) {
            ++it;
            continue;
        }
        doc->addResource(QTextDocument::ImageResource, QUrl(it.key()), blank);
        it = v.rendered.erase(it);
    }
}

QRect ChatLayout::slotOf(View& v, int block) const
{
    QTextBrowser* browser = v.browser;
    QTextDocument* doc    = browser->document();
    const QTextBlock b    = doc->findBlockByNumber(block);
    if (!b.isValid() || !b.isVisible())
        return {};
    QAbstractTextDocumentLayout* layout = doc->documentLayout();
    const QRectF                 r      = layout->blockBoundingRect(b);
    qreal                        bottom = r.bottom();
    for (QTextBlock n = b.next(); n.isValid(); n = n.next()) {
        if (!n.isVisible())
            continue;
        const qreal gap = qMax(n.blockFormat().topMargin(), b.blockFormat().bottomMargin());
        bottom          = qMax(bottom, layout->blockBoundingRect(n).top() - gap);
        break;
    }
    qreal rowTop = r.top();
    // 2.3 chat-visuals: a bubble's or a pill's padding reaches out of its row (hover repaints all of it).
    if (v.env.tokens.bubbles) {
        const layoutbubbles::Item item = layoutbubbles::itemOf(b, v.env);
        if (item.kind != layoutbubbles::Kind::None) {
            rowTop = qMin(rowTop, item.rect.top() - 1);
            bottom = qMax(bottom, item.rect.bottom() + 1);
        }
    }
    const int sy = browser->verticalScrollBar()->value();
    const int top = static_cast<int>(std::floor(rowTop)) - sy;
    return QRect(0, top, browser->viewport()->width(), qMax(1, static_cast<int>(std::ceil(bottom)) - sy - top));
}

void ChatLayout::paintLayer(View& v, QPainter& p, const QRegion& region, bool over)
{
    QTextBrowser* browser = v.browser;
    if (!browser || m_mode == Mode::Classic)
        return;
    QTextDocument*           doc  = browser->document();
    const layoutart::Colors& c    = v.env.colors;
    const layoutart::Tokens& t    = v.env.tokens;
    const qreal              sx   = browser->horizontalScrollBar()->value();
    const qreal              sy   = browser->verticalScrollBar()->value();
    const qreal              left = doc->documentMargin() - sx;
    p.save();
    p.setClipRegion(region);
    const QPair<int, int> shown = blocksShown(browser, 0.0); // once per paint (a layout query walks the blocks)
    if (over) {
        // Over the text: not over pictures (previews, albums, cards) and reply rows.
        QRegion clip = region;
        for (int n = shown.first; n <= shown.second && n >= 0; ++n) {
            for (const QRectF& r : m_chat->mediaRectsIn(browser, n))
                clip -= r.toAlignedRect();
        }
        p.setClipRegion(clip);
    }
    const int focus = m_chat->m_replies ? m_chat->m_replies->pendingBlock(browser) : -1;
    // 2.3 chat-visuals: bubbles and pills first (their own mention, hover and focus looks).
    QSet<int> shaped;
    if (t.bubbles) {
        const QVector<layoutbubbles::Item> items = layoutbubbles::itemsIn(doc, shown.first, shown.second, v.env);
        layoutbubbles::State state;
        state.hover = v.probing ? -1 : v.hover;
        state.focus = focus;
        layoutbubbles::paint(p, items, v.env, QPointF(-sx, -sy), state);
        for (const layoutbubbles::Item& item : items)
            shaped.insert(item.block);
    }
    if (v.probeFill && !over)
        p.fillRect(v.probeRect, c.hover); // the paint-under check's pixel (no bubble reaches it)
    // Rows that mention you (P2): a tint and a 3 px bar on the left, under everything else.
    for (int n = shown.first; n <= shown.second && n >= 0; ++n) {
        const QTextBlock b = doc->findBlockByNumber(n);
        if (!b.isVisible() || !layoutdoc::isMention(b) || shaped.contains(n))
            continue;
        const QRect r = slotOf(v, n);
        if (r.isEmpty() || !region.intersects(r))
            continue;
        p.fillRect(r, c.mentionTint);
        p.fillRect(QRect(r.left(), r.top(), 3, r.height()), c.mentionBar);
    }
    if (focus >= 0 && !shaped.contains(focus)) {
        const QRect r = slotOf(v, focus);
        if (!r.isEmpty()) {
            p.fillRect(r, c.hover);
            p.fillRect(QRect(r.left(), r.top(), 2, r.height()), c.focusBar);
        }
    }
    if (v.hover >= 0 && v.hover != focus && !v.probing && !shaped.contains(v.hover))
        p.fillRect(v.hoverSlot, c.hover);

    const auto lineBaseline = [&](const QTextBlock& b, int position, qreal* baseline) {
        const QTextLayout* tl = b.layout();
        if (!tl || tl->lineCount() == 0)
            return false;
        const QTextLine line = tl->lineForTextPosition(position - b.position());
        if (!line.isValid())
            return false;
        const QRectF br = doc->documentLayout()->blockBoundingRect(b);
        *baseline       = br.top() + line.y() + line.ascent() - sy;
        return true;
    };
    // The time of a hovered continuation, in the gutter.
    if (v.hover >= 0) {
        const QTextBlock         b    = doc->findBlockByNumber(v.hover);
        const layoutformat::Lead lead = layoutformat::leadOf(b);
        // (2.3.1: your messages on the right show their time on their bubble)
        if (lead.styled && lead.kind == layoutformat::Continuation && !layoutformat::isOwnRight(b)) {
            const QString time = layoutart::shortTime(lead.format.stringProperty(layoutformat::kTime), t.ampm);
            qreal         base = 0;
            if (!time.isEmpty() && lineBaseline(b, lead.bodyStart, &base)) {
                if (m_mode == Mode::Compact) {
                    layoutart::paintGutterTime(p, time, left, base, t, c, true);
                } else {
                    // 2.3 chat-visuals: left of its bubble (never on it), inside the viewport (x 0)
                    const qreal right = left + layoutart::gutterTimeRight(t);
                    layoutart::paintGutterTime(p, layoutart::gutterTimeText(time, t, right - 1), right, base, t, c, false);
                }
            }
        }
    }
    // Compact replies: the time in the gutter on the name's line, always.
    if (m_mode == Mode::Compact) {
        for (int n = shown.first; n <= shown.second && n >= 0; ++n) {
            const QTextBlock         b    = doc->findBlockByNumber(n);
            const layoutformat::Lead lead = layoutformat::leadOf(b);
            if (!lead.styled || lead.kind != layoutformat::CompactHead || lead.reply < 0 || !b.isVisible())
                continue;
            qreal         base = 0;
            const QString time = layoutart::shortTime(lead.format.stringProperty(layoutformat::kTime), t.ampm);
            if (!time.isEmpty() && lineBaseline(b, lead.object, &base))
                layoutart::paintGutterTime(p, time, left, base, t, c, true);
        }
    }
    // The hovered link: a full underline under the text's own (40 %) one.
    for (const QRectF& r : qAsConst(v.linkRects))
        p.fillRect(QRectF(r.left() - sx, r.top() - sy, r.width(), r.height()), c.link);
    p.restore();
}

void ChatLayout::checkPaintUnder(View& v)
{
    if (v.checked || !v.browser || v.hover < 0)
        return;
    v.checked              = true;
    QTextBrowser*  browser = v.browser;
    QTextDocument* doc     = browser->document();
    if (doc->rootFrame()->frameFormat().background().style() != Qt::NoBrush) {
        v.overlay = true; // the document paints its own background over ours
        ensureOverlay(v);
        return;
    }
    // A pixel of the hovered row where there is no text, with and without our tint (the viewport alone).
    // 2.3 chat-visuals: tinted on purpose in the first paint (a bubble's hover never reaches that far).
    QWidget*    vp = browser->viewport();
    const QRect probe(vp->width() - 3, v.hoverSlot.center().y(), 1, 1);
    if (!vp->rect().contains(probe))
        return;
    QImage with(1, 1, QImage::Format_ARGB32_Premultiplied);
    QImage without(1, 1, QImage::Format_ARGB32_Premultiplied);
    with.fill(Qt::transparent);
    without.fill(Qt::transparent);
    v.probeRect = probe;
    v.probeFill = true;
    vp->render(&with, QPoint(), QRegion(probe), QWidget::DrawWindowBackground);
    v.probeFill = false;
    v.probing   = true;
    vp->render(&without, QPoint(), QRegion(probe), QWidget::DrawWindowBackground);
    v.probing = false;
    if (with.pixel(0, 0) == without.pixel(0, 0)) {
        v.overlay = true; // the skin painted over it
        ensureOverlay(v);
    }
#ifdef TSMEDIA_TESTHOOKS
    ts3::log(QString::fromLatin1("[test] layout: paint-under check %1 (%2 vs %3)")
                 .arg(v.overlay ? QString::fromLatin1("failed, overlay") : QString::fromLatin1("ok"), QColor(with.pixel(0, 0)).name(), QColor(without.pixel(0, 0)).name()));
#endif
}

void ChatLayout::ensureOverlay(View& v)
{
    if (!v.browser || v.overlayWidget)
        return;
    const QPointer<QTextBrowser> guard(v.browser);
    auto*                        overlay = new Overlay(v.browser->viewport(), [this, guard](QPainter& p, const QRegion& region) {
        if (View* w = guard ? viewFor(guard.data()) : nullptr)
            paintLayer(*w, p, region, true);
    });
    v.overlayWidget = overlay;
    if (m_bar)
        m_bar->raise();
}

// ============================================================================================
// The pointer
// ============================================================================================

int ChatLayout::blockAt(View& v, const QPoint& pos, QRect* slot) const
{
    QTextBrowser*  browser = v.browser;
    QTextDocument* doc     = browser->document();
    const QPointF  docPos(pos.x() + browser->horizontalScrollBar()->value(), pos.y() + browser->verticalScrollBar()->value());
    const int      hit = doc->documentLayout()->hitTest(docPos, Qt::FuzzyHit);
    if (hit < 0)
        return -1;
    const QTextBlock b = doc->findBlock(hit);
    for (const QTextBlock& candidate : {b, b.previous(), b.next()}) {
        if (!candidate.isValid() || !candidate.isVisible())
            continue;
        const QRect r = slotOf(const_cast<View&>(v), candidate.blockNumber());
        if (r.contains(QPoint(qBound(0, pos.x(), qMax(0, r.width() - 1)), pos.y()))) {
            if (slot)
                *slot = r;
            return candidate.blockNumber();
        }
    }
    return -1;
}

bool ChatLayout::replyRowAt(View& v, const QPoint& pos, int* block) const
{
    if (m_mode != Mode::Cozy)
        return false;
    QTextBrowser*  browser = v.browser;
    QTextDocument* doc     = browser->document();
    const QPointF  docPos(pos.x() + browser->horizontalScrollBar()->value(), pos.y() + browser->verticalScrollBar()->value());
    const int      hit = doc->documentLayout()->hitTest(docPos, Qt::FuzzyHit);
    if (hit < 0)
        return false;
    const QTextBlock         b    = doc->findBlock(hit);
    const layoutformat::Lead lead = layoutformat::leadOf(b);
    if (!lead.styled || lead.kind != layoutformat::Head || lead.reply < 0)
        return false;
    layoutart::HeadGeometry g;
    QSizeF                  size;
    if (!layoutdoc::headGeometry(v.env, b, const_cast<ChatLayout*>(this)->dateFor(const_cast<View&>(v), b.blockNumber()), &g, &size) || g.replyRow.isEmpty())
        return false;
    const QRectF br  = doc->documentLayout()->blockBoundingRect(b);
    if (!b.layout() || b.layout()->lineCount() == 0)
        return false; // not laid out (QTextLine's methods need a line)
    const QTextLine line = b.layout()->lineAt(0);
    const QRectF picture(br.left() + line.cursorToX(lead.object - b.position()), br.top() + pictureTop(line, lead.format.toImageFormat()), size.width(), size.height());
    const QRectF row = g.replyRow.translated(picture.topLeft());
    if (!row.contains(docPos))
        return false;
    if (block)
        *block = b.blockNumber();
    return true;
}

void ChatLayout::updateHover(View& v, const QPoint& pos, bool moved)
{
    Q_UNUSED(moved);
    QTextBrowser* browser = v.browser;
    if (!browser || m_mode == Mode::Classic)
        return;
    QWidget* vp = browser->viewport();
    QRect    slot;
    const int n = blockAt(v, pos, &slot);

    // The hovered link (a body link: not a name, not a file shown as a preview).
    QVector<QRectF> links;
    const QString   href = browser->anchorAt(pos);
    if (!href.isEmpty() && n >= 0) {
        QTextDocument*   doc = browser->document();
        const QTextBlock b   = doc->findBlockByNumber(n);
        const QRectF     br  = doc->documentLayout()->blockBoundingRect(b);
        const QPointF    docPos(pos.x() + browser->horizontalScrollBar()->value(), pos.y() + browser->verticalScrollBar()->value());
        const int        hit = doc->documentLayout()->hitTest(docPos, Qt::FuzzyHit);
        for (auto it = b.begin(); !it.atEnd() && b.layout(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid() || !isBodyLink(f.charFormat()) || f.charFormat().anchorHref() != href)
                continue;
            if (hit < f.position() - 64 || hit > f.position() + f.length() + 64)
                continue;
            const QFontMetricsF fm(f.charFormat().font().resolve(doc->defaultFont()));
            const int           from = f.position() - b.position();
            const int           to   = from + f.length();
            for (int i = 0; i < b.layout()->lineCount(); ++i) {
                const QTextLine line = b.layout()->lineAt(i);
                const int       a    = qMax(from, line.textStart());
                const int       z    = qMin(to, line.textStart() + line.textLength());
                if (a >= z)
                    continue;
                const qreal x1 = line.cursorToX(a);
                const qreal x2 = line.cursorToX(z);
                const qreal y  = br.top() + line.y() + line.ascent() + qMax(1.0, fm.underlinePos());
                links.append(QRectF(br.left() + qMin(x1, x2), std::floor(y), qAbs(x2 - x1), qMax(1.0, std::round(fm.lineWidth()))));
            }
        }
    }
    bool sameLinks = links.size() == v.linkRects.size();
    for (int i = 0; sameLinks && i < links.size(); ++i)
        sameLinks = links.at(i) == v.linkRects.at(i);
    if (!sameLinks) {
        const qreal sx = browser->horizontalScrollBar()->value();
        const qreal sy = browser->verticalScrollBar()->value();
        for (const QRectF& r : qAsConst(v.linkRects))
            vp->update(r.translated(-sx, -sy).toAlignedRect().adjusted(-1, -1, 1, 1));
        for (const QRectF& r : qAsConst(links))
            vp->update(r.translated(-sx, -sy).toAlignedRect().adjusted(-1, -1, 1, 1));
        v.linkRects = links;
        v.linkHref  = href;
        if (v.overlayWidget)
            v.overlayWidget->update();
    }

    // A Cozy head's reply row: the hand, the name underlined, a click jumps.
    int        replyBlock = -1;
    const bool reply      = replyRowAt(v, pos, &replyBlock) && replyBlock == n;
    if (reply != v.replyHover) {
        v.replyHover = reply;
        ++v.renderStamp;
        vp->update(slot.isEmpty() ? v.hoverSlot : slot);
    }
    // A run's chip (P2): the hand, its hover look; a click opens or closes the run.
    const int chip = chipAt(v, pos);
    if (chip != v.chipHover) {
        if (v.chipHover >= 0)
            vp->update(slotOf(v, v.chipHover));
        v.chipHover = chip;
        ++v.renderStamp;
        if (chip >= 0)
            vp->update(slotOf(v, chip));
    }
    const bool hand = reply || chip >= 0;
    if (hand != v.handCursor) {
        v.handCursor = hand;
        m_chat->updateCursor(browser, hand, pos, true);
    }

    if (n != v.hover || slot != v.hoverSlot) {
        if (!v.hoverSlot.isEmpty())
            vp->update(v.hoverSlot);
        if (!slot.isEmpty())
            vp->update(slot);
        if (v.overlayWidget) {
            v.overlayWidget->update(v.hoverSlot);
            v.overlayWidget->update(slot);
        }
        v.hover     = n;
        v.hoverSlot = slot;
        if (n >= 0 && !v.checked)
            QTimer::singleShot(0, this, [this, guard = QPointer<QTextBrowser>(browser)] {
                if (View* w = guard ? viewFor(guard.data()) : nullptr)
                    checkPaintUnder(*w);
            });
    }
    placeBar(v);
}

void ChatLayout::clearHover(View& v)
{
    if (!v.browser)
        return;
    QWidget* vp = v.browser->viewport();
    if (!v.hoverSlot.isEmpty())
        vp->update(v.hoverSlot);
    if (v.overlayWidget)
        v.overlayWidget->update();
    if (!v.linkRects.isEmpty())
        vp->update();
    if (v.handCursor)
        m_chat->updateCursor(v.browser, false, QPoint(-1, -1));
    if (v.chipHover >= 0)
        vp->update(slotOf(v, v.chipHover));
    v.hover      = -1;
    v.hoverSlot  = QRect();
    v.linkRects.clear();
    v.replyHover = false;
    v.chipHover  = -1;
    v.handCursor = false;
    ++v.renderStamp;
    if (m_barIn == v.browser)
        hideBar();
}

QPoint ChatLayout::bodyPoint(View& v, int block) const
{
    QTextBrowser*    browser = v.browser;
    QTextDocument*   doc     = browser->document();
    const QTextBlock b       = doc->findBlockByNumber(block);
    if (!b.isValid() || !b.layout())
        return {};
    const int       at   = layoutformat::bodyStart(b) - b.position();
    const QTextLine line = b.layout()->lineForTextPosition(qMax(0, at));
    if (!line.isValid())
        return {};
    const QRectF br = doc->documentLayout()->blockBoundingRect(b);
    const qreal  x  = br.left() + line.cursorToX(at) + 2;
    const qreal  y  = br.top() + line.y() + line.height() / 2.0;
    return QPoint(qRound(x) - browser->horizontalScrollBar()->value(), qRound(y) - browser->verticalScrollBar()->value());
}

void ChatLayout::placeBar(View& v)
{
    QTextBrowser* browser = v.browser;
    const Settings& s     = Settings::instance();
    const bool held       = QApplication::mouseButtons() & Qt::LeftButton;
    bool       ok         = browser && m_mode != Mode::Classic && s.chatHoverActions && v.hover >= 0 && !held && !QApplication::activePopupWidget()
                 && browser->viewport()->width() >= kMinBarWidth && browser->viewport()->rect().intersects(v.hoverSlot);
    if (ok) {
        const layoutdoc::Row row = layoutdoc::read(browser->document()->findBlockByNumber(v.hover));
        ok                       = row.type == RowType::Message; // dividers get nothing, system rows the tint only
    }
    if (!ok) {
        if (m_barIn == browser)
            hideBar();
        return;
    }
    QWidget* vp = browser->viewport();
    if (!m_bar) {
        m_bar = new ActionBar(vp);
        connect(m_bar, &ActionBar::triggered, this, &ChatLayout::barAction);
        m_bar->installEventFilter(this);
    } else if (m_bar->parentWidget() != vp) {
        m_bar->hide();
        m_bar->setParent(vp);
    }
    if (m_barIn != browser || m_barBlock != v.hover)
        m_bar->setLook(v.env.colors, m_mode == Mode::Compact);
    const QString key = m_chat->reactableKeyIn(browser, v.hover);
    // 2.3 text reactions: a message without media gets the button too.
    const bool text = key.isEmpty() && m_chat->m_textReactions && m_chat->m_textReactions->canReact(browser, v.hover);
    m_bar->setReactVisible((!key.isEmpty() || text) && Settings::instance().showReactions);
    m_barIn    = browser;
    m_barBlock = v.hover;
    const QRect box = m_bar->barRect();
    QRect       want;
    // 2.3 chat-visuals: next to the hovered bubble's top right corner (on it when the bubble is that wide).
    // 2.3 live test: never over a message's text where that can be helped (layoutbubbles::barPlace); near the
    // chat's bottom it was pushed up over the bubble above.
    if (v.env.tokens.bubbles) {
        QTextDocument*            doc  = browser->document();
        const layoutbubbles::Item item = layoutbubbles::itemOf(doc->findBlockByNumber(v.hover), v.env);
        if (item.kind == layoutbubbles::Kind::Bubble) {
            const QPoint scroll(browser->horizontalScrollBar()->value(), browser->verticalScrollBar()->value());
            // What is on the rows the bar could reach must stay readable.
            QVector<QRect> keep;
            for (const QRectF& r : layoutbubbles::keepOutNear(doc, v.hover, box.height() + 8, v.env))
                keep << r.translated(-scroll).toAlignedRect();
            for (const QRectF& media : m_chat->mediaRectsIn(browser, v.hover))
                keep << media.toAlignedRect();
            // 2.3.1: beside the top left corner of your message on the right (never over its text).
            want = layoutbubbles::barPlace(box.size(), vp->rect(), item.rect.translated(-scroll).toAlignedRect(), keep, kBarRight, v.env.tokens.bubblePadX, item.right);
        }
    }
    if (want.isNull()) {
        want = QRect(vp->width() - kBarRight - box.width(), v.hoverSlot.top() - box.height() / 2, box.width(), box.height());
        for (const QRectF& media : m_chat->mediaRectsIn(browser, v.hover)) {
            if (media.toAlignedRect().intersects(want)) {
                want.moveTop(v.hoverSlot.top() - box.height() - 2); // fully above the row, never over its media
                break;
            }
        }
        want.moveTop(qBound(2, want.top(), qMax(2, vp->height() - box.height() - 2)));
        want.moveLeft(qBound(2, want.left(), qMax(2, vp->width() - box.width() - 2)));
    }
    m_bar->move(want.topLeft() - box.topLeft());
    m_bar->showBar(true);
    m_bar->raise();
}

void ChatLayout::hideBar(bool animate)
{
    if (m_bar)
        m_bar->hideBar(animate);
    m_barBlock = -1;
}

void ChatLayout::barAction(int action)
{
    QTextBrowser* browser = m_barIn;
    View*         v       = viewFor(browser);
    if (!v || m_barBlock < 0)
        return;
    const int block = m_barBlock;
    switch (action) {
    case ActionBar::React: {
        const QString key = m_chat->reactableKeyIn(browser, block);
        QAbstractButton* button = m_bar ? m_bar->button(ActionBar::React) : nullptr;
        if (!key.isEmpty() && m_chat->m_reactions && button)
            m_chat->m_reactions->openPickerAt(browser, key, QRect(button->mapToGlobal(QPoint(0, 0)), button->size()));
        else if (key.isEmpty() && m_chat->m_textReactions && button) // 2.3 text reactions: a message without media
            m_chat->m_textReactions->openPickerAt(browser, block, QRect(button->mapToGlobal(QPoint(0, 0)), button->size()));
        break;
    }
    case ActionBar::Reply:
        if (m_chat->m_replies)
            m_chat->m_replies->startReplyAt(browser, block);
        break;
    case ActionBar::Copy: {
        const QTextBlock b = browser->document()->findBlockByNumber(block);
        if (b.isValid() && m_chat->m_emoji) {
            const replydoc::Message m    = replydoc::parseBlock(b); // after the reply line's quote too
            const int               from = m.block >= 0 ? m.textStart : layoutformat::bodyStart(b);
            m_chat->m_emoji->copyText(browser, from, b.position() + b.length() - 1);
            if (m_bar)
                m_bar->flashCopied();
        }
        break;
    }
    case ActionBar::More: {
        // TeamSpeak's own menu for the message, with TS Media's items in it.
        const QPoint at = bodyPoint(*v, block);
        QWidget*     vp = browser->viewport();
        QCoreApplication::postEvent(vp, new QContextMenuEvent(QContextMenuEvent::Mouse, at, vp->mapToGlobal(at)));
        hideBar(false);
        break;
    }
    default:
        break;
    }
}

bool ChatLayout::hoverBlock(QTextBrowser* browser, int block, QPoint* at)
{
    View* v = viewFor(browser);
    if (!v)
        return false;
    const QPoint pos = bodyPoint(*v, block);
    if (pos.isNull())
        return false;
    updateHover(*v, pos, true);
    if (at)
        *at = pos;
    return v->hover == block;
}

void ChatLayout::keyboardMenu(QTextBrowser* browser)
{
    // The menu key or Shift+F10: TeamSpeak's menu for the message being replied to, the hovered one or the
    // one with the text cursor gets TS Media's items too.
    View* v = viewFor(browser);
    if (!v || !m_chat->m_replies)
        return;
    int block = m_chat->m_replies->pendingBlock(browser);
    if (block < 0)
        block = v->hover;
    if (block < 0)
        block = browser->textCursor().block().blockNumber();
    const QPoint at = bodyPoint(*v, block);
    if (at.isNull())
        return;
    m_chat->m_replies->prepareMenu(browser, at, browser->viewport()->mapToGlobal(at));
}

bool ChatLayout::toolTip(View& v, QEvent* event)
{
    auto*          he      = static_cast<QHelpEvent*>(event);
    QTextBrowser*  browser = v.browser;
    QTextDocument* doc     = browser->document();
    const QPointF  docPos(he->pos().x() + browser->horizontalScrollBar()->value(), he->pos().y() + browser->verticalScrollBar()->value());
    const int      hit = doc->documentLayout()->hitTest(docPos, Qt::FuzzyHit);
    if (hit < 0)
        return false;
    const QTextBlock         b    = doc->findBlock(hit);
    const layoutformat::Lead lead = layoutformat::leadOf(b);
    if (lead.styled && layoutformat::isOwnRight(b)) {
        // 2.3.1: the time on your message's bubble: the full date and time.
        const layoutdoc::OwnPlace place = layoutdoc::ownPlace(b, v.env);
        const QString             time  = lead.format.stringProperty(layoutformat::kTime);
        if (place.valid && place.time != layoutformat::TimeNone && !time.isEmpty() && place.timeRect.adjusted(-2, -2, 2, 2).contains(docPos)) {
            const QString text = layoutart::fullTimeLabel(dateFor(v, b.blockNumber()), time).toHtmlEscaped();
            const QPoint  shift(-browser->horizontalScrollBar()->value(), -browser->verticalScrollBar()->value());
            QToolTip::showText(he->globalPos(), QString::fromLatin1("<div style='white-space:pre'>%1</div>").arg(text), browser->viewport(),
                               place.timeRect.translated(shift).toAlignedRect());
            return true;
        }
    }
    if (!lead.styled || (lead.kind != layoutformat::Head && lead.kind != layoutformat::CompactHead && lead.kind != layoutformat::SystemPrefix))
        return false;
    const QTextImageFormat image = lead.format.toImageFormat();
    const QRectF           br    = doc->documentLayout()->blockBoundingRect(b);
    const QTextLine        line  = b.layout()->lineForTextPosition(lead.object - b.position());
    if (!line.isValid())
        return false;
    const QRectF picture(br.left() + line.cursorToX(lead.object - b.position()), br.top() + pictureTop(line, image), image.width(),
                         image.height());
    if (!picture.contains(docPos))
        return false;
    const QPointF local = docPos - picture.topLeft();
    const QDate   date  = dateFor(v, b.blockNumber());
    const QString time  = lead.format.stringProperty(layoutformat::kTime);
    const QPoint  shift(-browser->horizontalScrollBar()->value(), -browser->verticalScrollBar()->value());
    QString       text;
    QRectF        area;
    if (lead.kind == layoutformat::Head) {
        layoutart::HeadGeometry g;
        QSizeF                  size;
        layoutdoc::headGeometry(v.env, b, date, &g, &size);
        if (!g.replyRow.isEmpty() && g.replyRow.contains(local) && m_chat->m_replies) {
            text = m_chat->m_replies->replyToolTip(browser, b.blockNumber());
            area = g.replyRow;
        } else if (!g.time.isEmpty() && g.time.adjusted(-2, 0, 2, 0).contains(local)) {
            text = layoutart::fullTimeLabel(date, time).toHtmlEscaped();
            area = g.time;
        } else if (g.elided && g.name.contains(local)) {
            text = layoutdoc::read(b).nick.toHtmlEscaped(); // the whole nickname (untrusted: escaped)
            area = g.name;
        }
    } else if (local.x() < v.env.tokens.L || lead.kind == layoutformat::SystemPrefix) {
        // A compact head's or a system row's time.
        if (!time.isEmpty()) {
            text = layoutart::fullTimeLabel(date, time).toHtmlEscaped();
            area = QRectF(0, 0, lead.kind == layoutformat::SystemPrefix ? image.width() : v.env.tokens.L, image.height());
        }
    }
    if (text.isEmpty())
        return false;
    // Rich text built from i18n / escaped strings only (QToolTip's label outlives the plugin).
    QToolTip::showText(he->globalPos(), QString::fromLatin1("<div style='white-space:pre'>%1</div>").arg(text), browser->viewport(),
                       area.translated(picture.topLeft()).translated(shift).toAlignedRect());
    return true;
}

void ChatLayout::printIntro(QTextBrowser* browser)
{
    if (m_introDone || m_mode == Mode::Classic || !browser || !browser->isVisible())
        return;
    const uint64 sch = ts3::currentConnection();
    if (!sch || !ts3::isConnected(sch))
        return;
    m_introDone   = true;
    Settings& s   = Settings::instance();
    s.chatLayoutIntroShown = true;
    s.save();
    ts3::print(sch, i18n::t("[b]TS Media chat:[/b] new chat layout. Settings > Chat switches back to TeamSpeak classic."));
}

// ============================================================================================
// Avatars (P2; 2.3 chat-visuals: chatavatars.h)
// ============================================================================================

namespace {

constexpr int    kMaxAvatars     = 64;
constexpr int    kMaxAvatarFiles = 512;           // files TeamSpeak told us about, remembered
constexpr qint64 kRecheckMs      = 5 * 60 * 1000; // a missing avatar is looked for again after this (a found one: its file)

} // namespace

QImage ChatLayout::avatarFor(View& v, const QString& uid, int clientId)
{
    if (uid.isEmpty() || v.serverUid.isEmpty() || !Settings::instance().chatAvatars)
        return {};
    const QString key = v.serverUid + QLatin1Char('|') + uid;
    const qint64  now = QDateTime::currentMSecsSinceEpoch();
    auto          it  = m_avatars.find(key);
    if (it != m_avatars.end()) {
        m_avatarOrder.removeOne(key);
        m_avatarOrder.append(key);
        if (it->loading || now - it->checkedMs < kRecheckMs)
            return it->image;
        if (!it->image.isNull()) {
            // Now and then: still the same file (a new avatar replaces it)?
            chatavatars::Found same;
            same.file     = it->file;
            same.modified = it->modified;
            same.size     = it->size;
            it->checkedMs = now;
            if (chatavatars::unchanged(same))
                return it->image;
        }
    }
    // Where it may be (chatavatars.h): TeamSpeak's own file for the client while it is on the server (asked
    // each time: it may just have arrived), the one TeamSpeak told us about, then the caches by uid.
    QString       teamSpeak;
    bool          none   = false;
    const QString config = ts3::configDir();
    const uint64  sch    = ts3::connectionForServerUid(v.serverUid);
    if (sch) {
        anyID id = 0;
        if (uid == v.ownUid || uid == ts3::ownUid(sch))
            id = ts3::ownClientId(sch); // your own (TeamSpeak may keep it in no cache folder)
        else if (clientId > 0 && clientId <= 0xFFFF && ts3::clientUid(sch, static_cast<anyID>(clientId)) == uid)
            id = static_cast<anyID>(clientId);
        else
            id = ts3::clientIdByUid(sch, uid);
        if (id)
            teamSpeak = chatavatars::fromTeamSpeak(sch, id, &none);
    }
    const chatavatars::Query query = chatavatars::queryFor(teamSpeak, none, m_avatarFiles.value(key), config, v.serverUid, uid);
    if (!m_avatarOrder.contains(key))
        m_avatarOrder.append(key);
    while (m_avatarOrder.size() > kMaxAvatars) // (key is the last: kept)
        m_avatars.remove(m_avatarOrder.takeFirst());
    Avatar& a   = m_avatars[key];
    a.checkedMs = now;
    if (query.isEmpty()) {
        // Not a uid, or TeamSpeak says this person has no avatar: initials, not an old picture
        // from a cache (another server's, or the one they removed).
        if (!a.image.isNull()) {
            a.image = QImage();
            a.file.clear();
            avatarsChanged();
        }
        return {};
    }
    a.loading = true;
    m_pool->start(QRunnable::create([this, key, query] {
        const chatavatars::Found found = chatavatars::find(query); // untrusted files: bounded size, QImageReader only
        QMetaObject::invokeMethod(
            this, [this, key, found] { avatarLoaded(key, found.image, found.file, found.modified, found.size); }, Qt::QueuedConnection);
    }));
    return a.image;
}

void ChatLayout::avatarLoaded(const QString& key, const QImage& image, const QString& file, const QDateTime& modified, qint64 size)
{
    auto it = m_avatars.find(key);
    if (it == m_avatars.end())
        return;
    const bool changed = !(it->image.isNull() && image.isNull());
    it->loading        = false;
    it->image          = image;
    it->file           = file;
    it->modified       = modified;
    it->size           = size;
    it->checkedMs      = QDateTime::currentMSecsSinceEpoch();
    while (m_avatarOrder.size() > kMaxAvatars)
        m_avatars.remove(m_avatarOrder.takeFirst());
    if (changed)
        avatarsChanged(); // its heads are drawn again (the picture's signature changed)
}

void ChatLayout::avatarsChanged()
{
    for (auto v = m_views.begin(); v != m_views.end(); ++v) {
        ++v->renderStamp;
        if (v->browser && v->browser->isVisible())
            v->browser->viewport()->update();
    }
}

void ChatLayout::avatarUpdated(quint64 sch, int clientId, const QString& path)
{
    const QString uid    = ts3::clientUid(sch, static_cast<anyID>(clientId));
    const QString server = ts3::serverUid(sch);
    if (uid.isEmpty() || server.isEmpty() || uid.size() > 128 || server.size() > 128)
        return;
    const QString key = server + QLatin1Char('|') + uid;
    // 2.3 chat-visuals: TeamSpeak's file for this person, whatever its cache is called (empty: it went).
    if (path.isEmpty() || path.size() > 1000) {
        m_avatarFiles.remove(key);
    } else {
        if (m_avatarFiles.size() >= kMaxAvatarFiles && !m_avatarFiles.contains(key))
            m_avatarFiles.clear();
        m_avatarFiles.insert(key, QDir::cleanPath(path));
    }
    m_avatars.remove(key); // looked for again at once (a picture still being decoded is dropped when it comes)
    m_avatarOrder.removeOne(key);
    avatarsChanged();
}

// ============================================================================================
// Collapsed runs of events (P2)
// ============================================================================================

void ChatLayout::collapseRuns(View& v, QVector<int> blocks, int floor)
{
    QTextDocument* doc = v.document;
    if (!doc || blocks.isEmpty())
        return;
    std::sort(blocks.begin(), blocks.end());
    int covered = -1;
    int serial  = v.chipSerial;
    for (const int n : qAsConst(blocks)) {
        if (n <= covered)
            continue;
        covered = n;
        for (const layoutdoc::RunPlan& run : layoutdoc::planRuns(doc, n, n, v.expandedRuns, floor)) {
            layoutdoc::applyRun(doc, run, v.env, &serial);
            if (!run.rows.isEmpty())
                covered = qMax(covered, run.rows.last());
        }
    }
    v.chipSerial = serial;
}

int ChatLayout::chipAt(View& v, const QPoint& pos) const
{
    QTextBrowser*  browser = v.browser;
    QTextDocument* doc     = browser->document();
    const QPointF  docPos(pos.x() + browser->horizontalScrollBar()->value(), pos.y() + browser->verticalScrollBar()->value());
    const int      hit = doc->documentLayout()->hitTest(docPos, Qt::FuzzyHit);
    if (hit < 0)
        return -1;
    const QTextBlock b = doc->findBlock(hit);
    if (!b.isVisible() || !b.blockFormat().boolProperty(layoutformat::kRunHead) || !b.layout())
        return -1;
    const QRectF br = doc->documentLayout()->blockBoundingRect(b);
    for (const layoutdoc::ChipRef& chip : layoutdoc::chipsOf(b)) {
        if (!chip.toggle)
            continue;
        const QTextLine line = b.layout()->lineForTextPosition(chip.position - b.position());
        if (!line.isValid())
            continue;
        QTextCursor c(doc);
        c.setPosition(chip.position);
        c.setPosition(chip.position + 1, QTextCursor::KeepAnchor);
        const QTextImageFormat image = c.charFormat().toImageFormat();
        const QRectF           rect(br.left() + line.cursorToX(chip.position - b.position()) + 6, br.top() + pictureTop(line, image), image.width() - 6, image.height());
        if (rect.contains(docPos))
            return b.blockNumber();
    }
    return -1;
}

void ChatLayout::toggleRun(View& v, int block)
{
    QTextBrowser*  browser = v.browser;
    QTextDocument* doc     = v.document;
    if (!browser || !doc || doc != browser->document())
        return;
    const int                     floor = qMax(0, doc->blockCount() - replydoc::kMaxBlocks);
    const QVector<layoutdoc::RunPlan> before = layoutdoc::planRuns(doc, block, block, v.expandedRuns, floor);
    if (before.isEmpty() || before.first().tag <= 0)
        return;
    const int tag = before.first().tag;
    if (v.expandedRuns.contains(tag))
        v.expandedRuns.remove(tag);
    else
        v.expandedRuns.insert(tag);
    v.env.expandedRuns = v.expandedRuns;
    // The clicked row stays where it is (the rows below it come or go); a chat at the bottom stays there.
    const chatscroll::RowPlace place = chatscroll::captureRow(browser, block);
    {
        layoutformat::LayoutEditScope editing; // 2.3.1: ours (not another module's)
        QTextCursor                 batch(doc);
        batch.beginEditBlock();
        int serial = v.chipSerial;
        for (const layoutdoc::RunPlan& run : layoutdoc::planRuns(doc, block, block, v.expandedRuns, floor))
            layoutdoc::applyRun(doc, run, v.env, &serial);
        v.chipSerial = serial;
        batch.endEditBlock();
    }
    chatscroll::restoreRow(browser, place);
    emit documentEdited(browser);
    ++v.renderStamp;
    if (v.hover >= 0)
        v.hoverSlot = slotOf(v, v.hover);
    browser->viewport()->update();
}

// ============================================================================================
// Events
// ============================================================================================

bool ChatLayout::filterEvent(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    switch (type) {
    case QEvent::Paint:
    case QEvent::MouseMove:
    case QEvent::Leave:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseButtonRelease:
    case QEvent::ToolTip:
    case QEvent::Resize:
    case QEvent::DragEnter:
    case QEvent::ContextMenu:
    case QEvent::Wheel:
        break;
    default:
        return false;
    }
    View* v = viewForViewport(watched);
    if (!v || !v->browser)
        return false;
    QTextBrowser* browser = v->browser;
    switch (type) {
    case QEvent::Paint: {
        if (m_mode == Mode::Classic)
            return false;
        if (v->document != browser->document())
            return false;
        // Before the chat paints: the pictures it is about to show, then what goes under its text.
        renderVisible(*v);
        if (!v->overlay) {
            QPainter p(browser->viewport());
            paintLayer(*v, p, static_cast<QPaintEvent*>(event)->region(), false);
        }
        return false;
    }
    case QEvent::Resize:
        if (v->overlayWidget)
            v->overlayWidget->setGeometry(browser->viewport()->rect());
        schedule(0); // a new width (applied once it settles)
        return false;
    case QEvent::MouseMove: {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->buttons() & Qt::LeftButton) {
            hideBar(false); // a selection going on
            return false;
        }
        updateHover(*v, me->pos(), true);
        if (v->replyHover || v->chipHover >= 0)
            return true; // our cursor, not QTextBrowser's link handling (the head is a link)
        return false;
    }
    case QEvent::Leave:
        if (!(m_bar && m_bar->isVisible() && m_bar->underMouse()))
            clearHover(*v);
        return false;
    case QEvent::Wheel:
        return false;
    case QEvent::DragEnter:
        hideBar(false);
        return false;
    case QEvent::ContextMenu:
        hideBar(false);
        return false;
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        auto* me = static_cast<QMouseEvent*>(event);
        hideBar(false);
        int block = -1;
        if (me->button() == Qt::LeftButton && type == QEvent::MouseButtonPress) {
            const int chip = chipAt(*v, me->pos());
            if (chip >= 0) {
                v->chipPressed = true;
                toggleRun(*v, chip); // P2: a run of events opens or closes
                return true;
            }
        }
        if (me->button() == Qt::LeftButton && replyRowAt(*v, me->pos(), &block)) {
            // The reply row: taken before TeamSpeak's link click on the head.
            v->replyPressed    = true;
            ++v->renderStamp;
            v->replyPressBlock = block;
            browser->viewport()->update(slotOf(*v, block));
            return true;
        }
        return false;
    }
    case QEvent::MouseButtonRelease: {
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::LeftButton && v->chipPressed) {
            v->chipPressed = false;
            return true; // the chip's (TeamSpeak saw no press either)
        }
        if (me->button() != Qt::LeftButton || !v->replyPressed)
            return false;
        const int pressed  = v->replyPressBlock;
        v->replyPressed    = false;
        ++v->renderStamp;
        v->replyPressBlock = -1;
        browser->viewport()->update(slotOf(*v, pressed));
        int block = -1;
        if (replyRowAt(*v, me->pos(), &block) && block == pressed && m_chat->m_replies)
            m_chat->m_replies->activateReplyOf(browser, block); // jumps to the original and flashes it
        return true;
    }
    case QEvent::ToolTip:
        return m_mode != Mode::Classic && toolTip(*v, event);
    default:
        break;
    }
    return false;
}

bool ChatLayout::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_bar.data()) {
        if (event->type() == QEvent::Leave) {
            // Off the bar: back over the row, or out of the chat.
            if (View* v = viewFor(m_barIn.data())) {
                QWidget* vp = v->browser->viewport();
                if (vp->rect().contains(vp->mapFromGlobal(QCursor::pos())))
                    updateHover(*v, vp->mapFromGlobal(QCursor::pos()), true);
                else
                    clearHover(*v);
            }
        }
        return false;
    }
    // 2.7.3 (M1): a new font on a chat (Ctrl + mouse wheel, the zoom's sync of the other chats, TeamSpeak's chat font): the
    // rows' geometry (layoutart::tokensFor of the document's font) follows at once, not with the next line TeamSpeak adds
    // (a chat zoomed while hidden kept the larger geometry after a zoom back while shown). QTextEdit gives its document the
    // font after this filter (its changeEvent), so the step that reads it is posted, as for new lines (before TeamSpeak's
    // low-priority paint): refreshEnv sees the new key, the screen is restyled first and the rest in steps. A shown chat's
    // reader is read here, before Qt lays the chat out for the new font (what the user sees), and put back after that step
    // (quickStep): the new look rewraps the reader's message, which a share of a block (stepView's and ChatScale's place)
    // follows only to a few pixels. A chat still where the last zoom left it keeps that zoom's reader.
    if (event->type() == QEvent::FontChange && m_mode != Mode::Classic) {
        auto* browser = qobject_cast<QTextBrowser*>(watched);
        View* v       = viewFor(browser);
        if (v && v->document == browser->document() && browser->font() != browser->document()->defaultFont()) {
            if (browser->isVisible() && !v->zoomFresh) {
                // Live test fix (2.7.3): a gesture that began at the chat's end keeps the end. After its first notch the chat
                // is laid out for the new font past where the view is (ChatScale puts the end back at its settle), so the next
                // notch read the line at the top as the reader and the scale pass took it: 700-1900 px above the end after 8
                // notches in, also after zooming back (2.7.2 kept the end).
                const bool endHeld = v->zoomReader.bottom && m_chat->zoomPending(browser);
                if (!endHeld && !zoomReaderThere(*v))
                    v->zoomReader = chatscroll::captureReader(browser);
                v->zoomKeep  = !v->zoomReader.bottom && !v->zoomReader.cursor.isNull(); // the end: ChatScale's settle keeps it
                v->zoomFresh = v->zoomKeep;
            }
            if (!m_quickPosted) {
                m_quickPosted = true;
                QMetaObject::invokeMethod(this, [this] { quickStep(); }, Qt::QueuedConnection);
            }
        }
    }
    if (event->type() == QEvent::ContextMenu) {
        auto* ce = static_cast<QContextMenuEvent*>(event);
        if (ce->reason() == QContextMenuEvent::Keyboard) {
            for (auto it = m_views.begin(); it != m_views.end(); ++it) {
                if (it->browser.data() == watched) {
                    keyboardMenu(it->browser.data());
                    break;
                }
            }
        }
    }
    return false;
}

QString ChatLayout::describe(QTextBrowser* browser) const
{
    auto it = m_views.constFind(browser);
    if (it == m_views.constEnd() || !browser)
        return QString::fromLatin1("layout: not attached");
    QTextDocument* doc = browser->document();
    int            kinds[9] = {0};
    int            tagged   = 0;
    int            ownRight = 0; // 2.3.1
    int            fitted   = 0;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const layoutformat::Lead lead = layoutformat::leadOf(b);
        if (lead.styled)
            ++kinds[qBound(0, static_cast<int>(lead.kind), 8)];
        tagged += b.blockFormat().hasProperty(layoutformat::kBlockTag) ? 1 : 0;
        if (layoutformat::isOwnRight(b)) {
            ++ownRight;
            fitted += b.blockFormat().doubleProperty(layoutformat::kOwnFit) >= 0 ? 1 : 0;
        }
    }
    return QString::fromLatin1("layout: mode %1, %2 blocks, %3 tagged, heads %4, continuations %5, compact heads %6, system %7, dividers %8, epoch %9, overlay %10, "
                               "undo %11, f %12, G %13, L %14, pictures %15, history %16")
        .arg(static_cast<int>(m_mode))
        .arg(doc->blockCount())
        .arg(tagged)
        .arg(kinds[layoutformat::Head])
        .arg(kinds[layoutformat::Continuation])
        .arg(kinds[layoutformat::CompactHead])
        .arg(kinds[layoutformat::SystemPrefix])
        .arg(kinds[layoutformat::Divider])
        .arg(it->epoch)
        .arg(it->overlay ? 1 : 0)
        .arg(doc->isUndoRedoEnabled() ? 1 : 0)
        .arg(it->env.tokens.f)
        .arg(it->env.tokens.G)
        .arg(it->env.tokens.L)
        .arg(it->rendered.size())
        .arg(it->historyNext)
        + QString::fromLatin1(", bubbles %1, shapes %2, avatars %3/%4") // 2.3 chat-visuals
              .arg(it->env.tokens.bubbles ? 1 : 0)
              .arg(layoutbubbles::itemsIn(doc, 0, doc->blockCount() - 1, it->env).size())
              .arg(std::count_if(m_avatars.cbegin(), m_avatars.cend(), [](const Avatar& a) { return !a.image.isNull(); }))
              .arg(m_avatars.size())
        + QString::fromLatin1(", own right %1 (%2 blocks, %3 fitted), end gap %4") // 2.3.1
              .arg(it->env.ownRight ? 1 : 0)
              .arg(ownRight)
              .arg(fitted)
              .arg(layoutdoc::endGapExtra(doc));
}
