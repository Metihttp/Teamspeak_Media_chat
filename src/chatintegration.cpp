#include "chatintegration.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QImageIOHandler>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStyle>
#include <QTabBar>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextLayout>
#include <QTimer>
#include <QToolTip>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>

#include "audiocard.h" // 2.2 audio
#include "filedrag.h" // 2.2 drag-out
#include "albums.h" // 2.2 album
#include "safeimage.h" // 2.5: received pictures decoded by their bytes only
#include "chatemoji.h"     // 2.2 emoji
#include "chatinput.h"     // 2.2.1: TeamSpeak's placeholder in the chat input
#include "chatlayout.h"    // chat redesign
#include "chatreactions.h" // 2.2 reactions
#include "chattextreactions.h" // 2.3 text reactions
#include "chatreplies.h"   // 2.2 reply
#include "attachart.h"     // 2.3 attach: the menu's photo and document entries
#include "attachmenu.h"    // 2.3 attach
#include "chatpolls.h"     // 2.3 poll
#include "chatlinkpreviews.h" // 2.4 link previews
#include "emojiinput.h"       // 2.5 GIFs: the picker's GIFs tab
#include "giflibrary.h"       // 2.5 GIFs
#include "linkpreview/linkdoc.h"
#include "i18n.h"
#include "inlinemedia.h"
#include "layoutdoc.h" // 2.3.4: ownPrintLink
#include "mediaviewer.h"
#include "ownedtimer.h"
#include "settings.h"
#include "spoiler.h" // 2.2 spoiler
#include "uiutil.h"
#include "uploadtoast.h"
// 2.2 compose
#include <QTextEdit>

#include "composedialog.h"
#include "composehooks.h"
#include "composemodel.h"
#include "voicecard.h"       // 2.2 voice
#include "voicecontroller.h" // 2.2 voice
#include "chatscale.h" // 2.5 zoom
#include "previewpaint.h" // fontForRatio
#include "chatscroll.h"
#include "loadhold.h" // 2.7 (R-DEF-1): the reader's place while a chat is styled after a load
#include "showplace.h" // 2.7.1: a chat's place across Qt's move at its first Show
#include "chatzoom.h" // 2.7 F5
#include "darkmode.h" // 2.7 dark mode: DarkMode::isActive() for the chats' colours
#include "chattextspoilers.h"   // 2.7 F1: text spoilers
#include "chatautolink.h"       // 2.7.5: bare web addresses become links
#include "diagnosticscollect.h" // 2.7 F1: their counts in the diagnostic info
#include "inputformat.h"        // 2.7 F1: formatting in the chat input

namespace {

const QString kScheme = QStringLiteral("tsmedia:");

// Breathing room between the message line and its preview (and below it), in du (2.5 zoom: logical px = du x s).
// The gap is transparent padding inside the image object: a preview's QTextImageFormat is the content size plus
// both gaps. Geometry helpers work on the content size (contentSizeOf).
constexpr int kGapTop    = 14;
constexpr int kGapBottom = 4;

// Marks the line breaks insertPreview puts around a preview, so they can be told apart from the
// chat's own line breaks when previews are removed again.
constexpr int kSeparatorProperty = QTextFormat::UserProperty + 0x7453;

// 2.7.1: at a Disable's or Reload's unload, the pictures still in an older look whose still Core doesn't have at hand get
// a cheap decode for at most this long in all (ChatIntegration::drawForLook); the rest keep the picture they have. 2.7.2:
// a picture drawn while dark mode was on is drawn from the still it was drawn from (View::keptStills) and needs none of
// it; the budget is left for pictures never drawn in dark mode (in the look of a style picked while it was on).
constexpr qint64 kUnloadDecodeMs = 150;

// Content (drawn picture) size of a preview object in du, without the transparent gaps (2.5 zoom: the du size the
// object was laid out for, previewscale::kDuSizeProperty).
QSizeF contentSizeOf(const QTextImageFormat& format)
{
    const QSizeF du = previewscale::duSizeOf(format);
    return QSizeF(du.width(), qMax(0.0, du.height() - kGapTop - kGapBottom));
}

QTextCharFormat separatorFormat()
{
    QTextCharFormat format;
    format.setProperty(kSeparatorProperty, true);
    return format;
}

// Format of the character at position.
QTextCharFormat formatAt(QTextDocument* doc, int position)
{
    QTextCursor c(doc);
    c.setPosition(position);
    c.setPosition(position + 1, QTextCursor::KeepAnchor);
    return c.charFormat();
}

bool isOurSeparator(QTextDocument* doc, int position)
{
    return position >= 0 && doc->characterAt(position) == QChar::LineSeparator && formatAt(doc, position).boolProperty(kSeparatorProperty);
}

// 2.5 zoom: displayRatio is the screen's device px per du (PreviewScale::displayRatio): a picture drawn at a higher ratio
// (never below 1) is made smaller, smoothly, once padded.
QPixmap paddedPixmap(const QImage& content, qreal displayRatio)
{
    const qreal dpr = content.devicePixelRatio();
    QImage      out(content.width(), content.height() + qRound((kGapTop + kGapBottom) * dpr), QImage::Format_ARGB32_Premultiplied);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.drawImage(QPointF(0, kGapTop), content);
    p.end();
    return QPixmap::fromImage(previewscale::forDocument(out, displayRatio));
}

constexpr qint64 kMaxCopyPixels = 80LL * 1000 * 1000;

bool hasChatAncestor(const QWidget* w)
{
    for (const QWidget* p = w->parentWidget(); p; p = p->parentWidget()) {
        if (p->inherits("ChatTab") || p->inherits("ChatTabWidget") || p->inherits("MainWindowChatWidget"))
            return true;
    }
    return false;
}

struct TabText {
    QString text;
    bool    elided = false; // the client shortened it ("..."): text is only a prefix of the name
};

// Tab texts use '&' as the mnemonic marker ("&&" is a literal '&').
TabText cleanTabText(const QString& raw)
{
    TabText tab;
    tab.text.reserve(raw.size());
    for (int i = 0; i < raw.size(); ++i) {
        if (raw.at(i) != QLatin1Char('&')) {
            tab.text += raw.at(i);
        } else if (i + 1 < raw.size() && raw.at(i + 1) == QLatin1Char('&')) {
            tab.text += QLatin1Char('&');
            ++i;
        }
    }
    tab.text = tab.text.trimmed();
    if (tab.text.endsWith(QStringLiteral("..."))) {
        tab.text.chop(3);
        tab.elided = true;
    } else if (tab.text.endsWith(QChar(0x2026))) {
        tab.text.chop(1);
        tab.elided = true;
    }
    tab.text = tab.text.trimmed();
    return tab;
}

bool tabShows(const TabText& tab, const QString& name)
{
    if (tab.text.isEmpty() || name.isEmpty())
        return false;
    return tab.text == name || (tab.elided && name.startsWith(tab.text));
}

QString nicknameOf(uint64 sch, anyID client)
{
    char* name = nullptr;
    if (!ts3::funcs.getClientVariableAsString || ts3::funcs.getClientVariableAsString(sch, client, CLIENT_NICKNAME, &name) != ERROR_ok)
        return {};
    return ts3::takeString(name);
}

// The client a private chat tab is with: the exact nickname, or, for a shortened tab text, the only
// nickname it is the beginning of. 0 when that is not known (the partner left, was renamed, ...).
anyID clientForTab(uint64 sch, const TabText& tab)
{
    if (tab.text.isEmpty())
        return 0;
    if (const anyID exact = ts3::clientIdByNickname(sch, tab.text))
        return exact;
    if (!tab.elided || !ts3::funcs.getClientList || !ts3::funcs.freeMemory)
        return 0;
    anyID* clients = nullptr;
    if (ts3::funcs.getClientList(sch, &clients) != ERROR_ok || !clients)
        return 0;
    const anyID own     = ts3::ownClientId(sch);
    anyID       found   = 0;
    int         matches = 0;
    for (anyID* it = clients; *it; ++it) {
        if (*it != own && nicknameOf(sch, *it).startsWith(tab.text)) {
            found = *it;
            ++matches;
        }
    }
    ts3::funcs.freeMemory(clients);
    return matches == 1 ? found : 0;
}

// 2.5: the same end as ChatLayout's and ChatScale's (chatscroll::atBottom): the room the layout keeps under the last
// line counts as the end too, so previews coming in (a reload of the plugin, a scale pass) keep a chat at its end.
bool isAtBottom(QTextBrowser* b)
{
    return chatscroll::atBottom(b);
}

bool isMediaKind(MediaKind kind)
{
    return kind == MediaKind::Video || isPreviewableImage(kind);
}

// Key of a TS Media preview object, empty for anything else.
QString previewKeyOf(const QTextCharFormat& format)
{
    if (!format.isImageFormat())
        return {};
    const QString name = format.toImageFormat().name();
    return name.startsWith(kScheme) ? name.mid(kScheme.length()) : QString();
}

bool isTs3FileAnchor(const QTextCharFormat& format)
{
    return format.isAnchor() && format.anchorHref().contains(QLatin1String("ts3file"), Qt::CaseInsensitive);
}

// Pixels Core decodes the still at: the preview box (TS Media links) or the maximum box.
QSize stillPixelsFor(const MediaEntry& e, const PreviewStyle& style)
{
    const bool hasDims = e.link.width > 0 && e.link.height > 0;
    return (hasDims || e.kind == MediaKind::Video) ? previewLogicalSize(e, style) * style.dpr : QSize(style.maxWidth, style.maxHeight) * style.dpr;
}

// The video has started (a frame, a position): renderVideo() draws its control bar then.
bool videoStarted(const PlaybackOverlay& o, bool hasFrame)
{
    return hasFrame || o.playing || o.ended || o.positionMs > 0;
}

VoiceController::Host voiceHostFor(ChatIntegration* chat, Core* core); // 2.2.1 voice (the voice part below)

#ifdef TSMEDIA_TESTHOOKS
// 2.7 (R-DEF-1): a reader's place for the live tests' log: "end", "block B offset O" or "line block B offset O".
QString describeReader(const chatscroll::ReaderPlace& p)
{
    if (p.bottom)
        return QString::fromLatin1("end");
    if (p.cursor.isNull())
        return QString::fromLatin1("nothing");
    return QString::fromLatin1("%1block %2 offset %3")
        .arg(p.line ? QString::fromLatin1("line ") : QString())
        .arg(p.cursor.block().blockNumber())
        .arg(p.offset, 0, 'f', 1);
}

QString endName(LoadHold::End why)
{
    switch (why) {
    case LoadHold::End::User:
        return QString::fromLatin1("user");
    case LoadHold::End::Settled:
        return QString::fromLatin1("settled");
    case LoadHold::End::Cap:
        return QString::fromLatin1("cap");
    case LoadHold::End::Swapped:
        return QString::fromLatin1("swapped");
    case LoadHold::End::None:
        break;
    }
    return QString::fromLatin1("unloaded");
}
#endif

// 2.7 F1: the text spoilers' counts in the diagnostic info (the provider is a plain function: the module it reads).
QPointer<ChatTextSpoilers> g_textSpoilers;

diag::Section textSpoilerSection()
{
    return g_textSpoilers ? diag::Section{i18n::t("Formatting"), g_textSpoilers->diagnosticLines()} : diag::Section();
}

} // namespace

ChatIntegration::ChatIntegration(Core* core, QObject* parent)
    : QObject(parent)
    , m_core(core)
{
}

ChatIntegration::~ChatIntegration()
{
    // 2.7.1: no place is put back during the unload (its filters off, nothing queued).
    if (m_showPlace)
        m_showPlace->stop();
    // 2.7 F1: first: the input menu's catcher disarmed, the inputs' filters off, our menu actions gone.
    delete m_inputFormat;
    m_inputFormat = nullptr;
    // 2.7 (R-DEF-1): every chat's reader's place, once, before anything of ours gives a chat back (the first edit is
    // the text reactions' below): the end, or TeamSpeak's own text at the view's top (a message's top or a line of its
    // text, never one of our pictures, rows or cards). A chat whose load hold still keeps a place keeps that one. No
    // syncRange first: a chat at its end on a range Qt hasn't updated yet still reads as at its end (the reader's
    // intent). The holds go now, so none reacts to the teardown. RULE for later code: anything that edits a chat
    // document or changes a chat's font at unload goes between this block and the restore after `delete m_media`.
    struct KeptPlace {
        QPointer<QTextBrowser>  browser;
        chatscroll::ReaderPlace place;
        int                     number   = 0;
        bool                    fromHold = false;
    };
    QVector<KeptPlace> keptPlaces;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser && it->browser->document()->characterCount() > 1) {
            KeptPlace k;
            k.browser  = it->browser;
            k.number   = it->number;
            k.fromHold = it->hold && it->hold->active()
                         && (it->hold->place().bottom || it->hold->place().cursor.document() == it->browser->document());
            k.place = k.fromHold ? it->hold->place() : chatscroll::captureReader(it->browser);
            keptPlaces.append(k);
        }
        if (it->hold) {
            it->hold->onFinished = nullptr;
            delete it->hold;
            it->hold = nullptr;
        }
    }
    m_activeHolds = 0;
    // 2.7.1 dark mode, on a Disable or Reload only (beginUnload; never at TeamSpeak's Quit, where nothing of ours is drawn
    // while TeamSpeak tears its windows down): the pictures still in an older look get TeamSpeak's look now, since they
    // stay in its chats after the unload. That is every chat hidden since a theme change (dark mode's off just before, or
    // a toggle earlier) and the pictures a redraw for the look kept (lookOld). Inside this place bracket, while the layout
    // (its bubbles), the reactions (their rows) and the players are still there; dark mode laid these chats out for their
    // size already (its shutdown doesn't defer them).
    if (m_unloadDraws) {
        for (auto it = m_views.begin(); it != m_views.end(); ++it) {
            if (!it->browser)
                continue;
            if (it->lookPending)
                redrawForLook(it->browser, true, "at unload");
            else if (!it->lookOld.isEmpty())
                drawOldLooks(it->browser, it.value(), false, "at unload");
        }
    }
    // 2.5 zoom: every chat's coordinator first: timers stopped, its filter off the chat, no pass after this.
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->scaler) {
            it->scaler->prepareShutdown();
            delete it->scaler;
            it->scaler = nullptr;
        }
    }
    // 2.7 F5 / F6: the zoom's timers and filters go (a pending save is made; the chats keep their size: no font is set at
    // unload), and no background is sampled any more.
    if (m_zoom) {
        m_zoom->shutdown();
        delete m_zoom;
        m_zoom = nullptr;
    }
    if (m_sampleTimer)
        m_sampleTimer->stop();
    // 2.2 voice: first, while the players and Core exist: a recording is canceled, the mic given back.
    delete m_voice;
    m_voice = nullptr;
    // 2.2 reactions: its picker and hover state go first.
    delete m_reactions;
    m_reactions = nullptr;
    // 2.3 text reactions: the rows out of every chat (the layout, replies and emoji they sit among are still there).
    delete m_textReactions;
    m_textReactions = nullptr;
    // 2.2 album: the chats stay with TeamSpeak: messages we hid are shown and collapsed album links
    // given back (the grids stay, like single previews). m_mutating stays set: no rescan is queued now.
    m_mutating = true;
    // Chat redesign: the outermost layer goes first (every block back as TeamSpeak made it, the action bar
    // and overlays gone), while the replies, the emoji and the albums it sits on are still there.
    delete m_layout;
    m_layout = nullptr;
    // 2.7.5: every link we made of a bare web address back to TeamSpeak's text (also block and cursor formats TeamSpeak
    // copied from one, also in documents TeamSpeak swapped out), the timers gone: after the layout (it styled our links as
    // body links and gave them back as ours), before the text spoilers (a revealed spoiler's text may hold one).
    delete m_autoLinks;
    m_autoLinks = nullptr;
    // 2.7 F1: every text spoiler back to TeamSpeak's text (the replies, emoji and albums it sits among are still
    // there), the handler unregistered and deleted, the chat's cursor back.
    delete m_textSpoilers;
    m_textSpoilers = nullptr;
    // 2.4 link previews: every fetch canceled and joined, every card and link media out of every chat (after the
    // layout gave its blocks back: nothing it kept can bring a format of ours back).
    delete m_links;
    m_links = nullptr;
    // 2.3 attach / poll: the menu entries go, every poll card becomes its text again, polls.json is written.
    attachmenu::removeEntry(QString::fromLatin1("photo"));
    attachmenu::removeEntry(QString::fromLatin1("document"));
    delete m_polls;
    m_polls = nullptr;
    // 2.2 reply: quote lines given back, the reply bar out of TeamSpeak's layout, our menu items gone.
    delete m_replies;
    m_replies = nullptr;
    delete m_emoji; // 2.2 emoji: the chats get their text and emoticons back, the inputs their space
    m_emoji = nullptr;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser && it->document == it->browser->document())
            restoreAlbums(it->browser);
    }
    // Inline players are shut down here, synchronously, while Core still exists.
    delete m_media;
    m_media = nullptr;
    // 2.7 (R-DEF-1): the place taken at the top, back once after the last edit (the range synced). Each module above
    // keeps a place of its own in normal use; here their sum would lose it (albums given back above a chat at its end,
    // a card the view's top sat on, an offset scaled with a block's new height). The place is left on TeamSpeak's chat
    // widget for the next load (numbers only, chatscroll::Carry). RULE for later code: edits at unload go above this.
    for (const KeptPlace& k : qAsConst(keptPlaces)) {
        if (!k.browser)
            continue;
        chatscroll::restoreReader(k.browser, k.place);
        const QByteArray carry = chatscroll::encodeCarry(chatscroll::carryOf(k.browser, k.place));
        k.browser->setProperty(chatscroll::carryName(), carry.isEmpty() ? QVariant() : QVariant(carry));
#ifdef TSMEDIA_TESTHOOKS
        ts3::log(QString::fromLatin1("[test] place: chat %1 unload %2%3, scroll %4/%5")
                     .arg(k.number)
                     .arg(describeReader(k.place), k.fromHold ? QString::fromLatin1(" (from its load hold)") : QString())
                     .arg(k.browser->verticalScrollBar()->value())
                     .arg(k.browser->verticalScrollBar()->maximum()));
#endif
    }
    if (m_compose) // 2.2 compose: waits for its thumbnail workers (code of this DLL)
        delete m_compose.data();
    if (m_dropOverlay)
        delete m_dropOverlay.data();

    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser)
            it->browser->viewport()->removeEventFilter(this);
    }
    for (const auto& input : qAsConst(m_inputs)) {
        if (!input)
            continue;
        input->removeEventFilter(this);
        if (auto* area = qobject_cast<QAbstractScrollArea*>(input.data()))
            area->viewport()->removeEventFilter(this);
    }
    if (m_toast)
        delete m_toast.data();
    if (m_cursorOwner)
        m_cursorOwner->setCursor(m_savedCursor);
}

void ChatIntegration::start()
{
    // Queued: Core may emit while we are iterating a document.
    connect(m_core, &Core::entryChanged, this, &ChatIntegration::onEntryChanged, Qt::QueuedConnection);
    connect(m_core, &Core::uploadChanged, this, &ChatIntegration::onUploadChanged, Qt::QueuedConnection);
    connect(m_core, &Core::openRequested, this, &ChatIntegration::onOpenRequested, Qt::QueuedConnection);
    connect(m_core, &Core::captionSettled, this, &ChatIntegration::onCaptionSettled, Qt::QueuedConnection); // 2.2 compose

    // Created after our own entryChanged connection, so previews are re-laid out (and frame sizes
    // updated) before the controller reacts to the same change.
    m_media = new InlineMediaController(m_core, this);
    connect(m_media, &InlineMediaController::frameChanged, this, &ChatIntegration::onFrameChanged);
    connect(m_media, &InlineMediaController::openRequested, this, &ChatIntegration::openViewer, Qt::QueuedConnection);
    connect(m_media, &InlineMediaController::playbackStarted, this, [this] {
        if (m_viewer)
            m_viewer->pausePlayback();
        emit playbackStarted(); // 2.2 voice
    });
    // 2.2 spoiler: each step of a reveal crossfade is redrawn like a frame.
    m_reveals = new RevealFades(this);
    connect(m_reveals, &RevealFades::changed, this, &ChatIntegration::onFrameChanged);
    m_reactions = new ChatReactions(this, m_core); // 2.2 reactions
    m_voice = new VoiceController(voiceHostFor(this, m_core), this); // 2.2 voice
    connect(this, &ChatIntegration::playbackStarted, m_voice, &VoiceController::onPlaybackStarted);
    m_replies   = new ChatReplies(this, m_core);   // 2.2 reply
    m_emoji     = new ChatEmoji(this);             // 2.2 emoji
    // 2.2 integration: HD emoji move positions inside a chat's blocks without a rescan; the replies'
    // index of that chat is read again.
    connect(m_emoji, &ChatEmoji::documentEdited, m_replies, &ChatReplies::documentEdited);
    // Chat redesign: the layout moves positions inside blocks too (never blocks).
    m_layout = new ChatLayout(this, m_core);
    // 2.3 poll: poll cards (after the replies and before the layout in every scan).
    m_polls = new ChatPolls(this);
    // 2.3 attach: the paperclip's "Photo or video" and "Document" (attachmenu.h: orders 10 and 20).
    {
        const QPointer<ChatIntegration> self(this);
        attachmenu::Entry photo;
        photo.id      = QString::fromLatin1("photo");
        photo.order   = 10;
        photo.text    = [] { return i18n::t("Photo or video"); };
        photo.icon    = [] { return attachart::icon(attachart::Glyph::Photo); };
        photo.enabled = [] { return ts3::isConnected(ts3::currentConnection()); };
        photo.trigger = [self](QWidget* anchor) {
            if (self)
                self->pickFiles(anchor ? anchor->parentWidget() : nullptr, true);
        };
        attachmenu::addEntry(photo);
        attachmenu::Entry document = photo;
        document.id      = QString::fromLatin1("document");
        document.order   = 20;
        document.text    = [] { return i18n::t("Document"); };
        document.icon    = [] { return attachart::icon(attachart::Glyph::Document); };
        document.trigger = [self](QWidget* anchor) {
            if (self)
                self->pickFiles(anchor ? anchor->parentWidget() : nullptr, false);
        };
        attachmenu::addEntry(document);
    }
    connect(m_layout, &ChatLayout::documentEdited, m_replies, &ChatReplies::documentEdited);
    connect(m_layout, &ChatLayout::documentEdited, this, [this](QTextBrowser* browser) {
        if (View* view = viewFor(browser))
            view->positionsValid = false; // previews moved
        scheduleVisibilityUpdate();
    });
    m_textReactions = new ChatTextReactions(this); // 2.3 text reactions (after PeerHub made its hub)
    m_links         = new ChatLinkPreviews(this, m_core); // 2.4 link previews (message keys from the text reactions)
    // 2.7 F5: the saved chat zoom (before the first discover: every chat gets it in attachBrowser).
    {
        ChatZoom::Host zoomHost;
        zoomHost.endLoadHolds = [this] { endLoadHolds(); };
        zoomHost.discover     = [this] { discover(); };
        zoomHost.visible      = [this] { return visibleChatBrowser(); };
        zoomHost.placed       = [this](QTextBrowser* browser) { // 2.7.2 (D4): the zoom's place at a Show, kept by the pass
            View* view = viewFor(browser);
            if (!view || !view->scaler || !view->scaler->pending())
                return;
            view->scaler->retake();
#ifdef TSMEDIA_TESTHOOKS
            ts3::log(QString::fromLatin1("[test] place: chat %1 shown zoomed: its place kept, the scale pass took it (%2/%3)")
                         .arg(view->number)
                         .arg(browser->verticalScrollBar()->value())
                         .arg(browser->verticalScrollBar()->maximum()));
#endif
        };
        zoomHost.restyle = [this](QTextBrowser* browser) { // 2.7.2 (D4): the layout for the new font, before the first paint
            if (m_layout)
                m_layout->styleNow(browser);
        };
        m_zoom = new ChatZoom(zoomHost, this);
        connect(m_zoom, &ChatZoom::chatZoomChanged, this, &ChatIntegration::chatZoomChanged);
    }
    // 2.7.1: a chat filled while hidden shows its end at its first Show, also when TS Media's layout hid the line that
    // holds TeamSpeak's cursor (showplace.h); a load hold's place and one dark mode keeps for the Show win.
    {
        ShowPlace::Hooks hooks;
        hooks.heldPlace = [this](QTextBrowser* browser) -> const chatscroll::ReaderPlace* {
            const View* view = viewFor(browser);
            if (!view || !view->hold || !view->hold->active())
                return nullptr;
            const chatscroll::ReaderPlace& held = view->hold->place();
            return held.bottom || held.cursor.document() == browser->document() ? &held : nullptr;
        };
        hooks.placeWaits = [](QTextBrowser* browser) {
            const DarkMode* dark = DarkMode::instance();
            return dark && dark->placeWaits(browser);
        };
        hooks.placed = [this](QTextBrowser* browser) { // review fix: the zoom's scale pass keeps the place the Show got
            View* view = viewFor(browser);
            if (!view || !view->scaler || !view->scaler->pending())
                return;
            view->scaler->retake();
#ifdef TSMEDIA_TESTHOOKS
            ts3::log(QString::fromLatin1("[test] place: chat %1 shown: the pending scale pass took the place again (%2/%3)")
                         .arg(view->number)
                         .arg(browser->verticalScrollBar()->value())
                         .arg(browser->verticalScrollBar()->maximum()));
#endif
        };
#ifdef TSMEDIA_TESTHOOKS
        hooks.putBack = [this](QTextBrowser* browser, int before, int left, int now) {
            const View* view = viewFor(browser);
            ts3::log(QString::fromLatin1("[test] place: chat %1 shown: put back after the Show moved it (%2 -> %3, now %4/%5)")
                         .arg(view ? view->number : 0)
                         .arg(before)
                         .arg(left)
                         .arg(now)
                         .arg(browser->verticalScrollBar()->maximum()));
        };
#endif
        hooks.settled = [this](QTextBrowser* browser) { // 2.7.2 (D8): the links on screen that may load by themselves start
            if (m_links)                                    // right after the Show, before the first paint
                m_links->shown(browser);
        };
        m_showPlace = new ShowPlace(hooks, this);
    }
    // 2.7 F6: a chat's style-sheet background sampled outside any paint (design M8), then one restyle if it changed.
    m_sampleTimer = new QTimer(this);
    m_sampleTimer->setSingleShot(true);
    m_sampleTimer->setInterval(0);
    connect(m_sampleTimer, &QTimer::timeout, this, &ChatIntegration::sampleColors);
    // 2.7 F1: text spoilers (after the replies and before the text reactions in every scan) and the input's formatting.
    {
        ChatTextSpoilers::Host host;
        host.othersMutating = [this] { return m_mutating || ChatEmoji::isMutating() || ChatLayout::isMutating(); };
        host.setMutating    = [this](bool on) {
            const bool was = m_mutating;
            m_mutating     = on;
            return was;
        };
        host.edited = [this](QTextBrowser* browser) {
            if (m_replies) // positions inside its blocks moved
                m_replies->documentEdited(browser);
            if (View* view = viewFor(browser))
                view->positionsValid = false;
            scheduleVisibilityUpdate();
        };
        host.hid = [this](QTextBrowser* browser, int block) {
            if (m_layout) // its mention test reads the hidden text (bars) now
                m_layout->restyleSoon(browser, block);
        };
        // 2.7 F6 (design J3): the chat's effective colours (a gradient's or a sampled picture's background too), the ones
        // every other module and TS Media's lines use.
        host.colors    = [this](QTextBrowser* browser) {
            const chatcolors::Colors c = chatColorsOf(browser);
            return ChatTextSpoilers::Colors{c.base, c.text};
        };
        host.toolTip   = [this] { return spoilerToolTip(); };
        m_textSpoilers = new ChatTextSpoilers(host, this);
        g_textSpoilers = m_textSpoilers;
        diag::addSectionProvider(&textSpoilerSection);
        m_inputFormat                   = new InputFormat(this);
        m_inputFormat->showsPlaceholder = [this](const QTextEdit* input) {
            ChatInputs* inputs = m_emoji ? m_emoji->inputs() : nullptr;
            return inputs && inputs->showsPlaceholder(input);
        };
    }
    // 2.7.5: bare web addresses in messages become links like TeamSpeak's own (after the text spoilers and before the text
    // reactions in every scan; attached after the text spoilers and before the layout, so a new line is linked before
    // the layout styles it). No setting, no network: TeamSpeak's own click handling opens them.
    {
        ChatAutoLink::Host host;
        host.othersMutating = [this] { return m_mutating || ChatEmoji::isMutating() || ChatLayout::isMutating(); };
        host.setMutating    = [this](bool on) {
            const bool was = m_mutating;
            m_mutating     = on;
            return was;
        };
        host.linked = [this](QTextBrowser* browser, int block) {
            if (m_layout) // it styled the block before we linked in it (our edits are "mutating": it didn't see them)
                m_layout->restyleSoon(browser, block);
        };
        host.mentionNick = [this](QTextBrowser* browser) { // a mention of your nickname stays the layout's
            return m_layout ? m_layout->mentionNick(browser) : QString();
        };
        m_autoLinks = new ChatAutoLink(host, this);
    }

#ifdef TSMEDIA_TESTHOOKS
    QFile options(ts3::dataDir() + QStringLiteral("/selftest_options.txt"));
    if (options.open(QIODevice::ReadOnly)) {
        m_testRawChat = QString::fromUtf8(options.readAll()).contains(QLatin1String("nohide"), Qt::CaseInsensitive);
        if (m_testRawChat)
            ts3::log(QStringLiteral("[test] nohide: plugin-required notes stay visible and no previews are inserted for localhost links"));
        options.seek(0);
        m_testScrollTrace = QString::fromUtf8(options.readAll()).contains(QLatin1String("scrolltrace"), Qt::CaseInsensitive);
    }
#endif

    m_discoverTimer = new QTimer(this);
    m_discoverTimer->setInterval(1500);
    connect(m_discoverTimer, &QTimer::timeout, this, &ChatIntegration::discover);
    m_discoverTimer->start();

    m_visibilityTimer = new QTimer(this);
    m_visibilityTimer->setInterval(300);
    connect(m_visibilityTimer, &QTimer::timeout, this, &ChatIntegration::updateVisibleKeys);
    m_visibilityTimer->start();

    discover();
}

QWidget* ChatIntegration::mainWindow() const
{
    for (QWidget* w : QApplication::topLevelWidgets()) {
        if (qobject_cast<QMainWindow*>(w) && w->isVisible())
            return w;
    }
    return QApplication::activeWindow();
}

// ============================================================================================
// Discovery
// ============================================================================================

void ChatIntegration::discover()
{
    m_inputs.removeAll(QPointer<QWidget>());

    bool chatsChangedNow = false; // 2.7 dark mode: a new chat or a swapped document
    const auto widgets = QApplication::allWidgets();
    for (QWidget* w : widgets) {
        if (auto* browser = qobject_cast<QTextBrowser*>(w)) {
            if (!m_views.contains(browser) && hasChatAncestor(browser)) {
                attachBrowser(browser);
                chatsChangedNow = true;
            }
        } else if (w->inherits("ChatTabWidget")) {
            if (m_zoom) // 2.7 F5 (M4): a new tab is found when it arrives, zoomed before its first paint
                m_zoom->watchTabs(w);
        } else if (w->inherits("ChatLineEdit")) {
            bool known = false;
            for (const auto& input : qAsConst(m_inputs))
                known = known || input == w;
            if (!known)
                attachInput(w);
        }
    }

    // The client may swap documents (e.g. when reloading history); rescan when that happens.
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        View& v = it.value();
        if (v.browser && v.document != v.browser->document()) {
            v.document       = v.browser->document();
            v.positionsValid = false;
            v.resourced.clear();
            v.stale.clear();
            v.lookOld.clear();
            v.keptStills.clear(); // 2.7.2: the old document's pictures went with it
            v.lookPending = false; // 2.7.1: the scan draws the new document's pictures for the look it has
            if (v.scaler) // 2.5 zoom: the old document's pictures went with it; the books start again (review fix)
                v.scaler->resetLedger();
            if (v.hold) // 2.7 (R-DEF-1): its place was in the old document
                v.hold->finish(LoadHold::End::Swapped);
            watchDocument(v.browser, v.document);
            scheduleScan(v.browser);
            if (m_emoji) // 2.2 emoji
                m_emoji->documentSwapped(v.browser);
            if (m_autoLinks) // 2.7.5: the new document read newest first (before the layout styles it), the old one given back on unload
                m_autoLinks->documentSwapped(v.browser);
            if (m_layout) // chat redesign: the new document styled newest first, the old one given back on unload
                m_layout->documentSwapped(v.browser);
            if (m_textSpoilers) // 2.7 F1: the new document gets the handler and a full pass
                m_textSpoilers->documentSwapped(v.browser);
            chatsChangedNow = true; // 2.7 dark mode
        }
    }
    if (m_emoji) // chat redesign: TeamSpeak's emoticon button may come after its input
        m_emoji->rediscover();

    // Lines Core prints (upload results, warnings) use prefix colours for the chat's theme.
    updateLineColors(); // 2.7 F6: the visible chat's effective background and the colour setting
    if (chatsChangedNow)
        emit chatsChanged(); // 2.7 dark mode: themes what it doesn't know yet (DarkMode::checkDocuments)
}

void ChatIntegration::attachBrowser(QTextBrowser* browser)
{
    // 2.7 (R-DEF-1): the reader's place first, before anything of ours touches the chat (the zoom, the scale, the
    // layout): the place the last unload left on the chat widget if the chat is still exactly there (it has the offset
    // as the reader saw it in our look), else the place as it is now (the reader scrolled meanwhile: theirs wins). The
    // carry is removed in any case. An empty chat gets no hold.
    // 2.7.1: first, so its filter is the last of ours to see the chat's Show (right before QTextEdit's own showEvent).
    if (m_showPlace)
        m_showPlace->watch(browser);
    chatscroll::ReaderPlace place;
    bool                    holdPlace = false;
    bool                    carried   = false;
    {
        const QVariant carry = browser->property(chatscroll::carryName());
        if (carry.isValid())
            browser->setProperty(chatscroll::carryName(), QVariant());
        if (browser->document()->characterCount() > 1) {
            chatscroll::Carry c;
            carried   = carry.isValid() && chatscroll::decodeCarry(carry.toByteArray(), &c) && chatscroll::resolveCarry(browser, c, &place);
            holdPlace = true;
            if (!carried)
                place = chatscroll::captureReader(browser);
        }
    }
    // 2.7 F5 (design M3.1): the saved zoom after the place was taken and before the scale, so the first scale is the
    // zoomed one and no extra pass runs; a reload finds the chat zoomed already and sets no font. The load hold below
    // keeps the place through the relayout.
    if (m_zoom)
        m_zoom->attach(browser);

    View v;
    v.browser  = browser;
    v.document = browser->document();
    v.number   = ++m_chatNumbers; // 2.5 zoom: the log's chat number
    m_views.insert(browser, v);
    attachScale(browser); // 2.5 zoom

    connect(browser, &QObject::destroyed, this, [this, browser] {
        if (View* gone = viewFor(browser); gone && gone->scaler) { // 2.5 zoom
            gone->scaler->prepareShutdown();
            delete gone->scaler;
            gone->scaler = nullptr;
        }
        if (View* gone = viewFor(browser); gone && gone->hold) { // 2.7 (R-DEF-1)
            delete gone->hold;
            gone->hold = nullptr;
        }
        m_colorCache.remove(browser); // 2.7 F6
        m_views.remove(browser);
        scheduleVisibilityUpdate(); // players whose preview went with it are stopped
    });
    watchDocument(browser, v.document);
    connect(browser->verticalScrollBar(), &QScrollBar::valueChanged, this, [this, b = QPointer<QTextBrowser>(browser)] {
        scheduleVisibilityUpdate();
        // The chat moved under a still pointer (wheel, a new message): Qt sends no mouse move for that.
        // Deferred: refreshPreview / insertPreview scroll the chat themselves.
        QTimer::singleShot(0, this, [this, b] {
            if (b && m_media && !m_seeking && b->viewport()->underMouse())
                updateHoverAt(b, QPointF(b->viewport()->mapFromGlobal(QCursor::pos())), false);
        });
    });

    browser->viewport()->installEventFilter(this);
    browser->viewport()->setAcceptDrops(true);
    browser->viewport()->setMouseTracking(true);
    scheduleScan(browser);
    if (m_emoji) // 2.2 emoji (its event filter goes before ours: it only takes events on its own emoji)
        m_emoji->attach(browser);
    // 2.7 F1: the text spoilers before the layout, so their 0 ms pass hides what the chat holds before the layout's first
    // step styles it (a mention inside a hidden spoiler would tint the row; the pass also asks the layout to look again).
    if (m_textSpoilers)
        m_textSpoilers->attach(browser);
    // 2.7.5: after the text spoilers and before the layout: our watcher of the chat's changes comes before the layout's, so
    // a new line is linked before the layout styles it and before TeamSpeak paints it.
    if (m_autoLinks)
        m_autoLinks->attach(browser);
    if (m_layout) // chat redesign
        m_layout->attach(browser);

    // 2.7 (R-DEF-1): last, so its filters see the reader's wheel, click or key before any module may take it. It keeps
    // the place while the scan, the layout's history pass, the albums, polls, cards, replies, emoji and the scale pass
    // style the chat, and lets go at the reader's first input, once the chat is quiet with nothing left to style, or
    // after 30 s.
    if (holdPlace) {
        const QPointer<QTextBrowser> b(browser);
        auto* hold = new LoadHold(browser, place, [this, b] {
            View* view = b ? viewFor(b) : nullptr;
            return view && (view->scanQueued || (m_layout && m_layout->hasWork(b)) || (m_autoLinks && m_autoLinks->hasWork(b)));
        }, this);
        m_views[browser].hold = hold;
        m_activeHolds += hold->active() ? 1 : 0;
#ifdef TSMEDIA_TESTHOOKS
        const int number = m_views[browser].number;
        ts3::log(QString::fromLatin1("[test] place: chat %1 load %2 (%3)")
                     .arg(number)
                     .arg(describeReader(place), carried ? QString::fromLatin1("carried") : QString::fromLatin1("read now")));
        hold->onFinished = [this, hold, b, number](LoadHold::End why) {
            --m_activeHolds;
            if (why == LoadHold::End::None)
                return;
            ts3::log(QString::fromLatin1("[test] place: chat %1 hold ended (%2) after %3 ms, %4 correction(s), scroll %5/%6")
                         .arg(number)
                         .arg(endName(why))
                         .arg(hold->ageMs())
                         .arg(hold->corrections())
                         .arg(b ? b->verticalScrollBar()->value() : -1)
                         .arg(b ? b->verticalScrollBar()->maximum() : -1));
        };
#else
        Q_UNUSED(carried)
        hold->onFinished = [this](LoadHold::End) { --m_activeHolds; };
#endif
    }
#ifdef TSMEDIA_TESTHOOKS
    if (!holdPlace)
        ts3::log(QString::fromLatin1("[test] place: chat %1 attached empty (no hold), visible %2, scroll %3/%4")
                     .arg(m_views[browser].number)
                     .arg(browser->isVisible() ? 1 : 0)
                     .arg(browser->verticalScrollBar()->value())
                     .arg(browser->verticalScrollBar()->maximum()));
    if (m_testScrollTrace) { // a new chat's scroll bar for its first 12 s: who moves it shows in the lines around
        QElapsedTimer age;
        age.start();
        const int  number = m_views[browser].number;
        QScrollBar* bar   = browser->verticalScrollBar();
        const auto  trace = [b = QPointer<QTextBrowser>(browser), age, number](const char* what) {
            if (!b || age.elapsed() > 12000)
                return;
            QScrollBar* sb = b->verticalScrollBar();
            ts3::log(QString::fromLatin1("[test] trace: chat %1 %2 %3/%4 visible %5 viewport %6x%7 blocks %8 t %9")
                         .arg(number)
                         .arg(QString::fromLatin1(what))
                         .arg(sb->value())
                         .arg(sb->maximum())
                         .arg(b->isVisible() ? 1 : 0)
                         .arg(b->viewport()->width())
                         .arg(b->viewport()->height())
                         .arg(b->document()->blockCount())
                         .arg(age.elapsed()));
        };
        connect(bar, &QScrollBar::valueChanged, this, [trace] { trace("value"); });
        connect(bar, &QScrollBar::rangeChanged, this, [trace] { trace("range"); });
    }
#endif
}

void ChatIntegration::endLoadHold(QTextBrowser* browser)
{
    if (View* view = viewFor(browser); view && view->hold)
        view->hold->finish(LoadHold::End::User);
}

void ChatIntegration::endLoadHolds()
{
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->hold)
            it->hold->finish(LoadHold::End::User);
    }
}

bool ChatIntegration::zoomPending(QTextBrowser* browser)
{
    View* view = viewFor(browser);
    return view && view->scaler && view->scaler->pending();
}

void ChatIntegration::zoomRestyled(QTextBrowser* browser)
{
    View* view = viewFor(browser);
    if (!view || !view->scaler || !view->scaler->pending())
        return;
    view->scaler->retake();
#ifdef TSMEDIA_TESTHOOKS
    ts3::log(QString::fromLatin1("[test] place: chat %1 zoomed: the layout for the new font, the reader kept, the scale pass took it (%2/%3)")
                 .arg(view->number)
                 .arg(browser->verticalScrollBar()->value())
                 .arg(browser->verticalScrollBar()->maximum()));
#endif
}

void ChatIntegration::retakeScalePlaces()
{
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->scaler && it->scaler->pending())
            it->scaler->retake();
    }
}

void ChatIntegration::watchDocument(QTextBrowser* browser, QTextDocument* document)
{
    connect(document, &QTextDocument::contentsChange, this, [this, browser](int, int, int) {
        auto it = m_views.find(browser);
        if (it != m_views.end())
            it->positionsValid = false;
        // 2.2 emoji / chat redesign: their own edits need no rescan.
        if (!m_mutating && !ChatEmoji::isMutating() && !ChatLayout::isMutating())
            scheduleScan(browser);
    });
}

void ChatIntegration::attachInput(QWidget* input)
{
    m_inputs.append(input);
    input->installEventFilter(this);
    input->setAcceptDrops(true);
    if (auto* area = qobject_cast<QAbstractScrollArea*>(input)) {
        area->viewport()->installEventFilter(this);
        area->viewport()->setAcceptDrops(true);
    }
    if (auto* edit = qobject_cast<QTextEdit*>(input); edit && m_emoji) // 2.2 emoji: the emoji button, Ctrl+E
        m_emoji->attachInput(edit);
    if (auto* edit = qobject_cast<QTextEdit*>(input); edit && m_inputFormat) // 2.7 F1: the menu's formatting, Alt+Shift+S
        m_inputFormat->attach(edit);
}

ChatIntegration::View* ChatIntegration::viewFor(QTextBrowser* browser)
{
    if (!browser)
        return nullptr;
    auto it = m_views.find(browser);
    return it == m_views.end() ? nullptr : &it.value();
}

QTextBrowser* ChatIntegration::browserForViewport(QObject* viewport) const
{
    for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it) {
        if (it->browser && it->browser->viewport() == viewport)
            return it->browser;
    }
    return nullptr;
}

// ============================================================================================
// Scanning chat documents: hide notes, insert previews
// ============================================================================================

void ChatIntegration::scheduleScan(QTextBrowser* browser)
{
    auto it = m_views.find(browser);
    if (it == m_views.end() || it->scanQueued)
        return;
    it->scanQueued = true;
    QPointer<QTextBrowser> guard(browser);
    singleShotOwned(60, this, [this, guard] {
        if (!guard)
            return;
        auto vt = m_views.find(guard.data());
        if (vt == m_views.end())
            return;
        vt->scanQueued = false;
        scan(guard.data());
    });
}

bool ChatIntegration::testShowsRawChat(const MediaLink& link) const
{
#ifdef TSMEDIA_TESTHOOKS
    if (m_testRawChat) {
        const QString host = link.host.toLower();
        return host == QLatin1String("127.0.0.1") || host == QLatin1String("localhost") || host == QLatin1String("::1") || host == QLatin1String("[::1]");
    }
#endif
    Q_UNUSED(link);
    return false;
}

void ChatIntegration::scan(QTextBrowser* browser)
{
    QTextDocument* doc        = browser->document();
    View*          view       = viewFor(browser);
    const bool     previewsOn = Settings::instance().inlinePreviews;
    if (!view)
        return;
#ifdef TSMEDIA_TESTHOOKS
    if (m_testRawChat)
        requestSnapshot(browser, QStringLiteral("raw chat"));
#endif

    struct Link {
        int       start = 0;
        int       end   = 0;
        MediaLink link;
        QString   key;
    };
    // Document edits, applied back to front so earlier positions stay valid.
    struct Op {
        int     position = 0;
        int     length   = 0; // > 0: remove that many characters; 0: insert the preview of key
        QString key;
    };
    QVector<Op>   ops;
    QSet<QString> present;
    int           hiddenNotes = 0;
    // 2.2 album: the items of an album get no preview of their own (applyAlbums draws their grid).
    const AlbumPlan albumPlan = planAlbums(browser);

    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        QVector<Link> links;
        QVector<int>  anchorStarts; // every ts3file anchor, to bound the note of the previous one
        QSet<QString> previews;
        QString       lastHref;
        int           lastEnd = -1;

        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid())
                continue;
            const QTextCharFormat cf  = f.charFormat();
            const QString         key = previewKeyOf(cf);
            if (!key.isEmpty()) {
                previews.insert(key);
                continue;
            }
            if (!isTs3FileAnchor(cf))
                continue;

            const QString href  = cf.anchorHref();
            const int     start = f.position();
            const int     end   = start + f.length();
            if (href == lastHref && start == lastEnd) {
                if (!links.isEmpty() && links.last().end == start)
                    links.last().end = end; // same link split over several fragments
                lastEnd = end;
                continue;
            }
            anchorStarts.append(start);
            lastHref = href;
            lastEnd  = end;
            const MediaLink link = MediaLink::parse(href);
            // 2.4 link previews: never a link naming the made-up server of website files (forged: it would show the
            // file a viewer loaded from a website as this message's upload; Core::ensure refuses it too).
            if (link.isValid() && !linkstate::isWebLink(link))
                links.append({start, end, link, link.key()});
        }
        if (links.isEmpty())
            continue;

        const int blockEnd = block.position() + block.length() - 1;
        for (const Link& hit : qAsConst(links)) {
            const bool raw        = testShowsRawChat(hit.link);
            const bool hasPreview = previews.contains(hit.key);
            if (hasPreview)
                present.insert(hit.key);

            if (previewsOn && !raw)
                m_core->ensure(hit.link);

            // The "plugin required" note after a TS Media link is meant for clients without
            // the plugin: delete it (everything up to the next ts3file link or the block end,
            // except our own preview objects and line breaks).
            if (hit.link.isTsMedia() && !raw) {
                int limit = blockEnd;
                for (int start : qAsConst(anchorStarts)) {
                    if (start >= hit.end) {
                        limit = start;
                        break;
                    }
                }
                bool removed = false;
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const QTextFragment f = it.fragment();
                    if (!f.isValid())
                        continue;
                    const int fStart = f.position();
                    const int fEnd   = fStart + f.length();
                    if (fEnd <= hit.end || fStart >= limit || !previewKeyOf(f.charFormat()).isEmpty())
                        continue;
                    const QString text     = f.text();
                    int           runStart = -1;
                    const int     from     = qMax(hit.end, fStart);
                    const int     to       = qMin(limit, fEnd);
                    for (int p = from; p < to; ++p) {
                        if (text.at(p - fStart) == QChar::LineSeparator) {
                            if (runStart >= 0)
                                ops.append({runStart, p - runStart, QString()});
                            runStart = -1;
                        } else if (runStart < 0) {
                            runStart = p;
                        }
                    }
                    if (runStart >= 0)
                        ops.append({runStart, to - runStart, QString()});
                    removed = removed || from < to;
                }
                // A line break we put after the preview would end the block once the note is
                // gone (an empty line): drop it too. Everything else in the range is removed, so
                // the last kept character is either that line break or the preview itself.
                if (removed && limit == blockEnd) {
                    for (int p = limit - 1; p > hit.end; --p) {
                        const QChar ch = doc->characterAt(p);
                        if (ch == QChar::ObjectReplacementCharacter)
                            break;
                        if (ch != QChar::LineSeparator)
                            continue;
                        // Untagged separators right after a preview come from older plugin versions.
                        if (isOurSeparator(doc, p) || !previewKeyOf(formatAt(doc, p - 1)).isEmpty())
                            ops.append({p, 1, QString()});
                        break;
                    }
                }
                if (removed)
                    ++hiddenNotes;
            }

            // 2.2 album: an album item, or another link to one in the same message (the grid shows it).
            if (!hasPreview && previewsOn && !raw && !albumPlan.members.contains(hit.start) && !albumPlan.memberKeys.value(block.blockNumber()).contains(hit.key))
                ops.append({hit.end, 0, hit.key});
        }
    }

    // Previews that survived a document rebuild (or a plugin reload) get their image resource back,
    // and their layout size is corrected if it no longer matches (e.g. other gaps or chat width).
    for (const QString& key : qAsConst(present)) {
        if (!view->resourced.contains(key))
            refreshPreview(browser, key, false);
    }

    if (ops.isEmpty()) {
        applyAlbums(browser, albumPlan); // 2.2 album
        if (!present.isEmpty())
            browser->viewport()->update();
        if (m_polls) // 2.3 poll: poll messages become poll cards
            m_polls->afterScan(browser);
        if (m_replies) // 2.2 reply: quote lines become reply lines
            m_replies->afterScan(browser);
        if (m_textSpoilers) // 2.7 F1: text spoilers hidden (before anything gives a link in them a slot)
            m_textSpoilers->afterScan(browser);
        if (m_autoLinks) // 2.7.5: bare web addresses linked (after the spoilers hid theirs, before the layout styles them)
            m_autoLinks->afterScan(browser);
        if (m_textReactions) // 2.3 text reactions: the messages read, their reaction rows
            m_textReactions->afterScan(browser);
        if (m_links) // 2.4 link previews: the cards and media under web links
            m_links->afterScan(browser);
        if (m_layout) // chat redesign: the layout goes on last
            m_layout->afterScan(browser);
        return;
    }

    // Back to front; at the same position the note removal goes before the preview insertion.
    std::sort(ops.begin(), ops.end(), [](const Op& a, const Op& b) {
        if (a.position != b.position)
            return a.position > b.position;
        return a.length > b.length;
    });

    // 2.6 (R-DEF-1, design 8.1): the reader's place (a character, or the chat's end) is captured before the edits and
    // restored once after them and the albums, with the range synced (one syncRange per scan): a plain
    // setValue(maximum()) right after the edits landed short by their growth.
    const chatscroll::TextPlace place = chatscroll::captureText(browser);
    for (const Op& op : qAsConst(ops)) {
        if (op.length > 0) {
            m_mutating = true;
            QTextCursor c(doc);
            c.setPosition(op.position);
            c.setPosition(op.position + op.length, QTextCursor::KeepAnchor);
            c.removeSelectedText();
            m_mutating = false;
        } else {
            insertPreview(browser, op.position, op.key, false);
        }
    }
    if (albumPlan.active)
        applyAlbums(browser, planAlbums(browser)); // 2.2 album: planned again, the positions moved
    chatscroll::restoreText(browser, place);

    if (hiddenNotes > 0) {
#ifdef TSMEDIA_TESTHOOKS
        ts3::log(QStringLiteral("[test] hid %1 plugin-required note(s)").arg(hiddenNotes));
#endif
        requestSnapshot(browser, QStringLiteral("notes hidden"));
    }
    if (m_polls) // 2.3 poll: poll messages become poll cards
        m_polls->afterScan(browser);
    if (m_replies) // 2.2 reply: quote lines become reply lines
        m_replies->afterScan(browser);
    if (m_textSpoilers) // 2.7 F1: text spoilers hidden (before anything gives a link in them a slot)
        m_textSpoilers->afterScan(browser);
    if (m_autoLinks) // 2.7.5: bare web addresses linked (after the spoilers hid theirs, before the layout styles them)
        m_autoLinks->afterScan(browser);
    if (m_textReactions) // 2.3 text reactions: the messages read, their reaction rows
        m_textReactions->afterScan(browser);
    if (m_links) // 2.4 link previews: the cards and media under web links
        m_links->afterScan(browser);
    if (m_layout) // chat redesign: the layout goes on last
        m_layout->afterScan(browser);
    scheduleVisibilityUpdate();
}

PreviewStyle ChatIntegration::styleFor(QTextBrowser* browser) const
{
    const Settings& s = Settings::instance();
    PreviewStyle    style;
    // 2.7 F6: dark or light from the chat's effective background (chatcolors: the style sheet's solid colour, a gradient's
    // average, or a picture's sampled colour), and that background, text and link colour for every chat module.
    const chatcolors::Colors colors = chatColorsOf(browser);
    style.dark                      = colors.dark;
    style.base                      = colors.base;
    style.text                      = colors.text;
    style.link                      = colors.link;
    style.accent                    = colors.themeAccent; // 2.7 dark mode (live test): invalid unless it is on
    style.font = browser->font();
    if (style.font.pointSizeF() <= 0 && style.font.pixelSize() <= 0)
        style.font.setPointSizeF(9);
    // 2.5 zoom: everything below is in du; the chat's scale gives the canvas ratio R (previewscale.h).
    const PreviewScale scale = scaleOf(browser);
    style.dpr                = scale.ratio();
    style.font               = previewpaint::fontForRatio(style.font, style.dpr); // unhinted above R 1 (live test)
    // Chat redesign: previews sit in the layout's content column (G or L narrower).
    const int indent = m_layout ? m_layout->indentFor(browser) : 0;
    style.maxWidth  = previewscale::mediaMaxWidthDu(s.previewMaxWidth, previewAreaWidth(browser), indent, scale);
    style.maxHeight = s.previewMaxHeight;
    style.animate   = ui::animationsEnabled();
    // 2.3: in Cozy with bubbles every message is on a bubble: cards draw no panel of their own there.
    if (m_layout)
        style.bubbles = m_layout->bubbleSurfaces(browser);
    return style;
}

// 2.3: what the previews' bubbles look like, for "re-render when it changes" (bubbles switched, a new skin).
QString ChatIntegration::surfacesKey(const PreviewStyle& style)
{
    QString key;
    for (const QColor& c : style.bubbles)
        key += c.name() + QLatin1Char(',');
    return key;
}

// The viewport width as if the vertical scroll bar were shown. Previews sized by the actual width
// could keep toggling the bar: wider previews -> taller chat -> bar appears -> narrower previews ->
// shorter chat -> bar disappears -> ... With this width the bar never changes the layout.
int ChatIntegration::previewAreaWidth(QTextBrowser* browser) const
{
    const int viewportWidth = browser->viewport()->width();
    if (browser->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff)
        return viewportWidth;
    const QScrollBar* bar = browser->verticalScrollBar();
    if (bar->isVisibleTo(browser)) {
        // What the bar really takes (style sheets, spacing), for when it is hidden again.
        m_scrollBarExtent = qMax(0, browser->maximumViewportSize().width() - viewportWidth);
        return viewportWidth;
    }
    return viewportWidth - (m_scrollBarExtent > 0 ? m_scrollBarExtent : bar->sizeHint().width());
}

// ============================================================================================
// 2.5 zoom: the chat's scale (previewscale.h, chatscale.h)
// ============================================================================================

PreviewScale ChatIntegration::computeScaleFor(QTextBrowser* browser) const
{
    if (!browser)
        return PreviewScale();
    // The column a preview may use (the layout's content column) and the bubble's right edge (Cozy with bubbles).
    const int indent = m_layout ? m_layout->indentFor(browser) : 0;
    const int bubble = m_layout ? m_layout->bubbleRightFor(browser) : 0;
    return previewscale::computeScale(previewscale::chatPxOf(browser->document()), Settings::instance().previewScale, previewAreaWidth(browser) - indent,
                                      browser->document()->documentMargin(), bubble, browser->devicePixelRatioF());
}

PreviewScale ChatIntegration::scaleOf(QTextBrowser* browser) const
{
    const auto it = m_views.constFind(browser);
    if (it != m_views.constEnd() && it->scaler)
        return it->scale; // the one every object of the chat is laid out for
    return computeScaleFor(browser);
}

bool ChatIntegration::visibleChatScale(PreviewScale* scale, int* chatPx) const
{
    QTextBrowser* browser = visibleChatBrowser();
    if (!browser)
        return false;
    if (scale)
        *scale = scaleOf(browser);
    if (chatPx)
        *chatPx = previewscale::chatPxOf(browser->document());
    return true;
}

ChatScale* ChatIntegration::chatScale(QTextBrowser* browser) const
{
    const auto it = m_views.constFind(browser);
    return it == m_views.constEnd() ? nullptr : it->scaler;
}

QSizeF ChatIntegration::objectLogicalSize(const PreviewScale& scale, const QSize& duContent) const
{
    return scale.toLogical(QSizeF(duContent.width(), duContent.height() + kGapTop + kGapBottom));
}

void ChatIntegration::attachScale(QTextBrowser* browser)
{
    View* view = viewFor(browser);
    if (!view || view->scaler)
        return;
    const QPointer<QTextBrowser> b(browser);
    ChatScale::Host              host;
    host.compute   = [this, b] { return b ? computeScaleFor(b) : PreviewScale(); };
    host.apply     = [this, b](const PreviewScale& scale) {
        if (b)
            applyScale(b, scale);
    };
    host.after     = [this, b] {
        if (b)
            afterScale(b);
    };
    host.changed   = [this, b](const PreviewScale& scale) {
        if (b)
            logScale(b, scale);
    };
    // A FontChange on the chat (Ctrl + wheel, the chat font, a monitor move): a pass, the place captured now (before
    // Qt lays the chat out with the new font).
    host.fontEvent = [this, b] {
        if (View* v = b ? viewFor(b) : nullptr; v && v->scaler) {
#ifdef TSMEDIA_TESTHOOKS // 2.7.2 (D4): the live test's trace of what starts a pass
            if (!v->scaler->pending())
                ts3::log(QString::fromLatin1("[test] scale: chat %1 pass from a font event at %2/%3").arg(v->number).arg(b->verticalScrollBar()->value()).arg(b->verticalScrollBar()->maximum()));
#endif
            v->scaler->request();
        }
    };
    // 2.7 F6: a new palette or style (a skin, a custom sheet): the chat's colours are read again (its background sampled
    // again later, the last sample in use until then), and TS Media's lines follow the visible chat. Never on a font
    // change (a zoom notch can't change the background; review fix).
    host.styleEvent = [this, b] {
        if (b) {
            invalidateColors(b);
            if (b == visibleChatBrowser())
                updateLineColors(b);
        }
    };
    host.swapped   = [this, b](const QString& name, int module) {
        if (b)
            pictureSwapped(b, name, module);
    };
    host.log       = [this, b](const QString& line) {
        if (View* v = b ? viewFor(b) : nullptr)
            ts3::log(QStringLiteral("[scale] chat %1 %2").arg(v->number).arg(line));
    };
    view->scaler = new ChatScale(browser, host, this);
    view->scale  = computeScaleFor(browser);
    view->scaler->setScale(view->scale);
    logScale(browser, view->scale);
}

void ChatIntegration::checkScale(QTextBrowser* browser, bool force)
{
    View* view = viewFor(browser);
    if (!view || !view->scaler || !browser)
        return;
    if (view->scaler->pending())
        return; // the pass that is coming computes it
    // Cheap inputs first (Paint runs this up to 30 times a second while a video plays): QFontInfo and the scale only
    // when one of them changed.
    const QFont font   = browser->document()->defaultFont();
    const int   width  = previewAreaWidth(browser);
    const int   indent = m_layout ? m_layout->indentFor(browser) : 0;
    const int   bubble = m_layout ? m_layout->bubbleRightFor(browser) : 0;
    const int   preset = Settings::instance().previewScale;
    const int   dpi    = browser->logicalDpiY();
    const qreal dpr    = browser->devicePixelRatioF();
    const bool  same   = qFuzzyCompare(font.pointSizeF() + 2, view->keyPoint + 2) && font.pixelSize() == view->keyPixel && font.family() == view->keyFamily
                      && dpi == view->keyDpi && qFuzzyCompare(dpr, view->keyDpr) && width == view->keyWidth && preset == view->keyPreset
                      && indent == view->keyIndent && bubble == view->keyBubble;
    if (same && !force)
        return;
    view->keyPoint  = font.pointSizeF();
    view->keyPixel  = font.pixelSize();
    view->keyFamily = font.family();
    view->keyDpi    = dpi;
    view->keyDpr    = dpr;
    view->keyWidth  = width;
    view->keyPreset = preset;
    view->keyIndent = indent;
    view->keyBubble = bubble;
    if (!computeScaleFor(browser).sameAs(view->scale)) {
#ifdef TSMEDIA_TESTHOOKS // 2.7.2 (D4): the live test's trace of what starts a pass
        ts3::log(QString::fromLatin1("[test] scale: chat %1 pass from a %2 check at %3/%4")
                     .arg(view->number)
                     .arg(force ? QString::fromLatin1("forced") : QString::fromLatin1("paint"))
                     .arg(browser->verticalScrollBar()->value())
                     .arg(browser->verticalScrollBar()->maximum()));
#endif
        view->scaler->request();
    }
}

void ChatIntegration::applyScale(QTextBrowser* browser, const PreviewScale& scale)
{
    View* view = viewFor(browser);
    if (!view || !browser || view->document != browser->document())
        return;
    const bool wasScaling = m_scaling;
    m_scaling             = true;
    view->scale           = scale;
    // Our objects (uploaded media, albums, a link's media): the du size each was laid out for, at the new scale. No
    // drawing: the pictures (drawn at the old ratio) are stale; what is near the view is drawn after the pass, the
    // rest when it comes near (Qt scales the old picture until then, off screen).
    ensurePositions(*view);
    QTextDocument* doc         = browser->document();
    const bool     wasMutating = m_mutating;
    m_mutating                 = true;
    for (const PreviewPos& pp : qAsConst(view->previews)) {
        QTextCursor c(doc);
        c.setPosition(pp.position);
        c.setPosition(pp.position + 1, QTextCursor::KeepAnchor);
        QTextImageFormat f = c.charFormat().toImageFormat();
        if (!f.isValid() || !f.name().startsWith(kScheme))
            continue;
        const QSizeF du   = previewscale::duSizeOf(f);
        const QSizeF want = scale.toLogical(du);
        if (qFuzzyCompare(f.width(), want.width()) && qFuzzyCompare(f.height(), want.height()))
            continue;
        previewscale::setObjectSize(f, du, scale);
        c.setCharFormat(f);
    }
    m_mutating = wasMutating;
    ensurePositions(*view);
    for (auto it = view->positionsByKey.constBegin(); it != view->positionsByKey.constEnd(); ++it)
        view->stale.insert(it.key());
    // The width path (scheduleRelayout) is up to date with this scale.
    const PreviewStyle style = styleFor(browser);
    // 2.5 zoom live test: a scale pass keeps each object's du size, but the column in du shrinks when the scale grows
    // or the chat narrows (the fit), and the width path above won't run for it. Objects now wider than the chat itself
    // would make it scroll sideways until they come near the view: they are laid out again after the pass, wherever
    // they are (refreshPreview keeps the reader's place for those above the view). Only those: an object that merely
    // lost some of its margin still fits, and drawing every picture of a long chat at once stalls TeamSpeak.
    view->overColumn.clear();
    const qreal room = previewAreaWidth(browser) - (m_layout ? m_layout->indentFor(browser) : 0) - 2 * doc->documentMargin();
    for (auto it = view->formatSizes.constBegin(); it != view->formatSizes.constEnd(); ++it) {
        if (scale.toLogical(QSizeF(it.value())).width() > room + 0.5)
            view->overColumn.insert(it.key());
    }
    view->layoutWidth        = style.maxWidth;
    view->layoutDpr          = style.dpr;
    view->layoutDark         = style.dark;
    view->layoutBubbles      = surfacesKey(style);
    view->layoutAccent       = style.accent;
    if (m_links) // link cards and strips
        m_links->applyScale(browser, scale);
    if (m_polls)
        m_polls->applyScale(browser, scale);
    if (m_replies) // chrome: reply lines follow c
        m_replies->applyChromeScale(browser);
    if (m_textReactions) // chrome: reaction rows under text follow c
        m_textReactions->applyChromeScale(browser);
    m_scaling = wasScaling;
}

void ChatIntegration::afterScale(QTextBrowser* browser)
{
    View* view = viewFor(browser);
    if (!view || !browser)
        return;
    // What is near the view now is drawn at the new ratio (a column-limited preview may get another du size here:
    // refreshPreview keeps the reader's place for it). The rest stays stale until it comes near.
    const QSet<QString> stale = view->stale;
    const QSet<QString> over  = view->overColumn;
    view->overColumn.clear();
    QSet<QString> drawn;
    for (const QString& key : stale) {
        if (onScreen(browser, *view, key)) {
            refreshPreview(browser, key, false);
            drawn.insert(key);
        }
    }
    // Wider than the column at the new scale: laid out again now, on screen or not (never a sideways scroll bar).
    for (const QString& key : over) {
        if (!drawn.contains(key))
            refreshPreview(browser, key, false);
    }
    browser->viewport()->update(); // cards, polls and reply lines are drawn right before the chat paints
    scheduleVisibilityUpdate();    // players get their new frame sizes
}

void ChatIntegration::pictureSwapped(QTextBrowser* browser, const QString& name, int module)
{
    switch (module) {
    case ChatScale::Media:
        if (View* view = viewFor(browser); view && name.startsWith(kScheme)) {
            view->stale.insert(name.mid(kScheme.length())); // drawn again within 400 px of the view
            view->lookOld.remove(name.mid(kScheme.length())); // 2.7.1: a blank is in no look (nothing of it to keep)
            view->keptStills.remove(name.mid(kScheme.length())); // 2.7.2: nor anything to draw it from again
        }
        break;
    case ChatScale::Links:
        if (m_links)
            m_links->pictureSwapped(browser, name);
        break;
    case ChatScale::Polls:
        if (m_polls)
            m_polls->pictureSwapped(browser, name);
        break;
    case ChatScale::Replies:
        if (m_replies)
            m_replies->pictureSwapped(browser, name); // drawn again before the chat paints it on screen
        break;
    case ChatScale::TextReactions:
        if (m_textReactions)
            m_textReactions->pictureSwapped(browser, name);
        break;
    default:
        break;
    }
}

void ChatIntegration::putChromePicture(QTextDocument* doc, const QString& name, const QPixmap& pixmap, int module)
{
    if (!doc || name.isEmpty())
        return;
    for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it) {
        if (it->browser && it->browser->document() == doc && it->scaler) {
            it->scaler->putPicture(name, pixmap, module); // a blank or a null pixmap books (almost) nothing
            return;
        }
    }
    doc->addResource(QTextDocument::ImageResource, QUrl(name), pixmap);
}

void ChatIntegration::dropChromePicture(QTextDocument* doc, const QString& name)
{
    if (!doc || name.isEmpty())
        return;
    for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it) {
        if (it->browser && it->browser->document() == doc && it->scaler)
            it->scaler->forget(name);
    }
    doc->addResource(QTextDocument::ImageResource, QUrl(name), QVariant());
}

void ChatIntegration::logScale(QTextBrowser* browser, const PreviewScale& scale) const
{
    const auto it = m_views.constFind(browser);
    if (it == m_views.constEnd() || !browser)
        return;
    const QFont   font   = browser->document()->defaultFont();
    const QScreen* screen = browser->screen();
    const QSize   size   = screen ? screen->size() : QSize();
    // No names, no message text.
    ts3::log(QStringLiteral("[scale] chat %1 font \"%2\" pt %3 px %4 dpiY %5 dpr %6 screen %7x%8 preset %9 s %10 c %11 R %12")
                 .arg(it->number)
                 .arg(font.family())
                 .arg(font.pointSizeF())
                 .arg(previewscale::chatPxOf(browser->document()))
                 .arg(browser->logicalDpiY())
                 .arg(browser->devicePixelRatioF())
                 .arg(size.width())
                 .arg(size.height())
                 .arg(Settings::instance().previewScale)
                 .arg(scale.s(), 0, 'f', 2)
                 .arg(scale.c(), 0, 'f', 2)
                 .arg(scale.ratio(), 0, 'f', 2));
}

MediaStill ChatIntegration::stillFor(const QString& key, const QSize& box)
{
    if (m_stillOverride) {
        for (const KeptStill& kept : *m_stillOverride) {
            if (kept.key != key)
                continue;
            // 2.7.3 (M3): drawn from nothing while dark mode was on (the placeholder): nothing now too, Core not asked (it
            // would count a stand-in for a still still being read, and the picture would keep its dark drawing). 2.7.3 review:
            // drawn from its blurhash (kept without its image): that blurhash for this box, as Core makes it.
            if (kept.still.image.isNull()) {
                if (kept.still.source != MediaStill::BlurHash)
                    return kept.still;
                MediaStill s  = m_core->blurHashStill(key, box);
                s.notAPicture = kept.still.notAPicture;
                return s;
            }
            // The kept still for this box, as Core fits a still of another size (otherSizeStill): a still smaller than
            // the box it was made for is the picture's own size (never upscaled), otherwise it fills the box.
            MediaStill  s      = kept.still;
            const QSize size   = s.image.size();
            const bool  whole  = kept.box.isValid() && size.width() < kept.box.width() && size.height() < kept.box.height();
            const QSize target = box.isEmpty() || box == kept.box ? size
                                 : whole                         ? size.scaled(box, Qt::KeepAspectRatio).boundedTo(size).expandedTo(QSize(1, 1))
                                                                 : size.scaled(box, Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
            if (target != size)
                s.image = s.image.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            return s;
        }
    }
    const quint64    standIns = m_core->stillStandIns();
    const MediaStill s        = m_core->still(key, box);
    // While dark mode is on: the stills a picture is drawn from. 2.7.3 (M3): every one, a stand-in too (a blurhash, a smaller
    // copy, a preview) and nothing (a null image: the placeholder), so a picture first drawn in dark mode while its file's
    // still was being read on a worker is drawn again from exactly that for TeamSpeak's look (2.7.2 kept no still for it and
    // the unload left its dark drawing). A stand-in: Core counted one, or it isn't the file's own still. 2.7.3 review: a
    // blurhash is kept without its image (Core makes it again at once from the link, and caches it): it books nothing in the
    // chat's picture budget, where its bytes swapped far cards for blanks while dark mode was on.
    if (m_recordStills) {
        KeptStill kept{key, box, s, m_core->stillStandIns() != standIns || s.image.isNull() || s.source != MediaStill::Full};
        if (s.source == MediaStill::BlurHash)
            kept.still.image = QImage();
        m_recorded.append(kept);
    }
    return s;
}

QVector<ChatIntegration::KeptStill> ChatIntegration::keptAfterDraw(View& view, const QString& key) const
{
    if (!DarkMode::isActive())
        return {}; // drawn for TeamSpeak's look: nothing to keep
    return m_recorded.isEmpty() ? view.keptStills.value(key) : m_recorded;
}

qint64 ChatIntegration::keptBytes(const QVector<KeptStill>& kept)
{
    qint64 bytes = 0;
    for (const KeptStill& k : kept)
        bytes += k.still.image.sizeInBytes();
    return bytes;
}

QImage ChatIntegration::renderFor(QTextBrowser* browser, const QString& key, QSize* logicalSize)
{
    if (albums::isObjectId(key))
        return renderAlbumFor(browser, key, logicalSize); // 2.2 album
    const MediaEntry* e = m_core->entry(key);
    if (!e)
        return {};

    PreviewStyle style   = styleFor(browser);
    const bool   hasDims = e->link.width > 0 && e->link.height > 0;
    const bool   media   = isMediaKind(e->kind);
    // Pointer feedback: hovered while the mouse is over it, pressed while the left button that went
    // down on it is held there (a seek drag is not a press of the picture).
    // Only in the chat it is hovered in: the same file in another chat (or tab) looks normal.
    // 2.2 album: not while it is hovered in an album (the same file can be a tile of a grid too).
    style.hovered    = !m_hoverKey.isEmpty() && key == m_hoverKey && browser == m_hoverBrowser && m_hoverObject == key;
    style.pressed    = style.hovered && key == m_pressedKey && browser == m_pressBrowser && !m_seeking;
    style.revealOnly = !media && e->state == MediaState::Ready && m_core->isUnsafeToOpen(key);
    // 2.2 spoiler: covered while hidden, then the crossfade after a reveal.
    style.concealOpacity = spoilerCoverOpacity(key);
    if (media && style.concealOpacity <= 0.0 && browser->isVisible())
        m_core->noteShownOpen(key);
    const QSize stillPixels = stillPixelsFor(*e, style);
    QSize       size;
    QImage      img;
    bool        fromStill = false;

    const InlineMediaController::Mode mode = m_media ? m_media->mode(key) : InlineMediaController::Mode::Still;
    if (mode == InlineMediaController::Mode::Video) {
        const QImage     frame  = m_media->frame(key);
        const MediaStill poster = frame.isNull() ? stillFor(key, stillPixels) : MediaStill();
        PlaybackOverlay  o      = m_media->overlay(key);
        if (browser != m_hoverBrowser)
            o.hover = VideoZone::None; // the pointer is over this video in another chat
        if (style.pressed) // hidden controls can't be aimed at: the press is on the picture
            o.pressed = m_pressControlsVisible ? o.hover : VideoZone::Body;
        img = renderVideo(*e, frame, poster, o, style, &size);
    } else if (mode == InlineMediaController::Mode::Audio) { // 2.2 audio: the player card
        PlaybackOverlay o = m_media->overlay(key);
        if (browser != m_hoverBrowser)
            o.hover = VideoZone::None; // the pointer is over this card in another chat
        o.pressed = style.pressed ? o.hover : VideoZone::None;
        img       = renderAudioCard(*e, o, style, &size);
        m_media->setFrameSize(key, size * style.dpr, style.dpr); // paces the card's progress repaints
    } else if (mode == InlineMediaController::Mode::Animated) {
        const QImage frame = m_media->frame(key);
        if (!frame.isNull())
            img = renderAnimatedFrame(*e, frame, style, &size);
    } else if (mode == InlineMediaController::Mode::Loop) {
        // 2.5: a looping link video is drawn exactly like an animated GIF (its frame, or its poster as the still).
        MediaEntry shown = *e;
        shown.kind       = MediaKind::AnimatedImage;
        const QImage frame = m_media->frame(key);
        if (!frame.isNull())
            img = renderAnimatedFrame(shown, frame, style, &size);
        else
            img = renderPreview(shown, stillFor(key, stillPixels), style, &size);
        fromStill = frame.isNull();
    }
    if (img.isNull()) {
        img       = renderPreview(*e, media ? stillFor(key, stillPixels) : MediaStill(), style, &size);
        fromStill = true;
    }

    // Frames are produced at the size they are shown at. Without link dimensions the still decides
    // the layout (frames must not change it).
    if (m_media && media) {
        // 2.5 zoom: du x R (GIF frames are decoded at most at ratio 2 and never above their size: inlinemedia.cpp).
        if (hasDims || e->kind == MediaKind::Video)
            m_media->setFrameSize(key, previewLogicalSize(*e, style) * style.dpr, style.dpr);
        else if (fromStill)
            m_media->setFrameSize(key, size * style.dpr, style.dpr);
    }
    // 2.2 reactions: the reaction row under the media and the add button (outside previewLogicalSize).
    if (m_reactions)
        img = m_reactions->compose(browser, key, img, style, &size);
    if (logicalSize)
        *logicalSize = size;
    return img;
}

void ChatIntegration::insertPreview(QTextBrowser* browser, int position, const QString& key, bool keepPlace)
{
    QSize size;
    m_recordStills = DarkMode::isActive(); // 2.7.2 (D1): the stills it is drawn from, while dark mode is on
    m_recorded.clear();
    const QImage img = renderFor(browser, key, &size);
    m_recordStills = false;
    if (img.isNull())
        return;

    QTextDocument*           doc    = browser->document();
    const bool               bottom = isAtBottom(browser);
    const QUrl               url(kScheme + key);
    View*                    drawn  = viewFor(browser);
    const QVector<KeptStill> kept   = drawn ? keptAfterDraw(*drawn, key) : QVector<KeptStill>();
    if (ChatScale* scaler = chatScale(browser)) // 2.5 zoom: booked for the chat's picture budget (2.7.2: its kept stills too)
        scaler->putPicture(url.toString(), paddedPixmap(img, scaleOf(browser).displayRatio()), ChatScale::Media, keptBytes(kept));
    else
        doc->addResource(QTextDocument::ImageResource, url, paddedPixmap(img, scaleOf(browser).displayRatio()));
    if (View* view = viewFor(browser)) {
        if (kept.isEmpty())
            view->keptStills.remove(key);
        else
            view->keptStills.insert(key, kept);
        view->resourced.insert(key);
        view->lookOld.remove(key); // 2.7.1: drawn for the look the chat has now
        // While a relayout is pending, the older previews still have the width it was queued for:
        // overwriting it would make the relayout believe they are up to date.
        if (!view->relayoutQueued) {
            const PreviewStyle style = styleFor(browser);
            view->layoutWidth        = style.maxWidth;
            view->layoutDpr          = style.dpr;
            view->layoutDark         = style.dark;
            view->layoutBubbles      = surfacesKey(style);
            view->layoutAccent       = style.accent;
        }
    }

    m_mutating = true;
    QTextCursor c(doc);
    c.setPosition(position);
    const QTextCharFormat separator = separatorFormat();
    c.insertText(QString(QChar::LineSeparator), separator);

    QTextImageFormat image;
    image.setName(url.toString());
    // 2.5 zoom: du x s on whole device px, the du size kept next to it.
    previewscale::setObjectSize(image, QSizeF(size.width(), size.height() + kGapTop + kGapBottom), scaleOf(browser));
    c.insertImage(image);
    if (!c.atBlockEnd())
        c.insertText(QString(QChar::LineSeparator), separator);
    m_mutating = false;

    if (keepPlace && bottom)
        chatscroll::toBottom(browser); // 2.6 (R-DEF-1): the range synced first
#ifdef TSMEDIA_TESTHOOKS
    ts3::log(QStringLiteral("[test] preview inserted for ") + key);
#endif
    requestSnapshot(browser, QStringLiteral("preview inserted for ") + key);
}

bool ChatIntegration::refreshPreview(QTextBrowser* browser, const QString& key, bool pixelsOnly, bool keepDrawn)
{
    View* view = viewFor(browser);
    if (!view)
        return false;
    ensurePositions(*view);
    if (!albums::isObjectId(key))
        refreshAlbumsOf(browser, key, pixelsOnly); // 2.2 album: the grids that show it are drawn again too
    const auto found = view->positionsByKey.constFind(key);
    if (found == view->positionsByKey.constEnd())
        return false;
    const QVector<int> positions = found.value();

    if (pixelsOnly && !onScreen(browser, *view, key)) {
        view->stale.insert(key); // redrawn by updateVisibleKeys once it can be seen again
        return false;
    }

    const quint64 standIns = m_core->stillStandIns();
    QSize         size;
    m_recordStills = DarkMode::isActive(); // 2.7.2 (D1): the stills it is drawn from, while dark mode is on
    m_recorded.clear();
    const QImage img = renderFor(browser, key, &size);
    m_recordStills = false;
    if (img.isNull())
        return false;
    if (keepDrawn && m_core->stillStandIns() != standIns && view->resourced.contains(key)) {
        // 2.7.1: a redraw for the look keeps the picture it has rather than one with a stand-in still (the photo would
        // become its blurhash, a smaller copy or "Can't preview" until a decode lands, or for good at the unload). Drawn
        // near the view (stale), by the decode's entryChanged, at the Show or a Disable's unload (lookOld).
        view->lookOld.insert(key);
        view->stale.insert(key);
        return false;
    }

    QTextDocument*           doc  = browser->document();
    const QVector<KeptStill> kept = keptAfterDraw(*view, key);
    if (ChatScale* scaler = chatScale(browser)) // 2.5 zoom: booked for the chat's picture budget (2.7.2: its kept stills too)
        scaler->putPicture(kScheme + key, paddedPixmap(img, scaleOf(browser).displayRatio()), ChatScale::Media, keptBytes(kept));
    else
        doc->addResource(QTextDocument::ImageResource, QUrl(kScheme + key), paddedPixmap(img, scaleOf(browser).displayRatio()));
    if (kept.isEmpty())
        view->keptStills.remove(key);
    else
        view->keptStills.insert(key, kept);
    view->resourced.insert(key);
    view->stale.remove(key);
    view->lookOld.remove(key); // 2.7.1: drawn for the look the chat has now

    // 2.5 zoom: sizes are compared in du (the formats keep theirs), never as converted logical sizes.
    if (view->formatSizes.value(key) != size) {
        // The layout size changed (plain links once the picture is known, chat resized, ...).
        const bool    bottom = isAtBottom(browser);
        const QString name   = kScheme + key;
        // 2.2 reactions: a preview wholly above the visible part that grows or shrinks (a reaction row
        // appearing or going) must not move what the user is reading.
        const QSize oldSize = view->formatSizes.value(key);
        bool        above   = !bottom && oldSize.isValid();
        for (int pos : positions) {
            const QRectF r = previewRect(browser, pos, QSizeF(oldSize));
            above          = above && r.isValid() && r.bottom() <= 0;
        }
        m_mutating           = true;
        for (int pos : positions) {
            QTextCursor c(doc);
            c.setPosition(pos);
            c.setPosition(pos + 1, QTextCursor::KeepAnchor);
            QTextImageFormat f = c.charFormat().toImageFormat();
            if (f.name() != name)
                continue;
            previewscale::setObjectSize(f, QSizeF(size.width(), size.height() + kGapTop + kGapBottom), scaleOf(browser));
            c.setCharFormat(f);
        }
        m_mutating = false;
        if (View* v = viewFor(browser))
            v->formatSizes.insert(key, size);
        browser->viewport()->update();
        if (m_scaling) {
            // 2.5 zoom: inside a ChatScale pass the place comes back once, at its end.
        } else if (bottom) {
            chatscroll::toBottom(browser); // 2.6 (R-DEF-1): the range synced first
        } else if (above) { // 2.2 reactions: scroll anchoring
            doc->documentLayout()->documentSize(); // lays out the change, so the range is current
            QScrollBar*        bar   = browser->verticalScrollBar();
            const PreviewScale scale = scaleOf(browser);
            const qreal        grew  = objectLogicalSize(scale, size).height() - objectLogicalSize(scale, oldSize).height();
            bar->setValue(bar->value() + qRound(positions.size() * grew));
        }
        scheduleVisibilityUpdate();
    } else {
        // Cheap path: same layout, only the pixels of the preview's rect change.
        for (int pos : positions) {
            const QRectF r = previewRect(browser, pos, QSizeF(size));
            if (r.isValid())
                browser->viewport()->update(r.toAlignedRect().adjusted(-2, -2, 2, 2));
            else
                browser->viewport()->update();
        }
    }
    requestSnapshot(browser, (pixelsOnly ? QStringLiteral("frame of ") : QStringLiteral("preview refreshed for ")) + key);
    return true;
}

void ChatIntegration::refreshAll()
{
    updateLineColors(); // 2.7 F6: Settings::chatLineColor
    if (m_emoji) // 2.2 emoji
        m_emoji->settingsChanged();
    if (m_layout) // chat redesign: a new layout (everything back first, then the new one in steps)
        m_layout->settingsChanged();
    if (m_links) // 2.4 link previews: off: fetches canceled, every slot out (the scans below put them back when on)
        m_links->settingsChanged();
    if (m_textSpoilers) // 2.7 F1: revealSpoilers (everything revealed, or what the setting revealed hidden again)
        m_textSpoilers->settingsChanged();
    const bool previewsOn = Settings::instance().inlinePreviews;
    if (m_media) {
        m_media->settingsChanged();
        if (!previewsOn)
            m_media->stopAll();
    }

    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        QTextBrowser* b = it->browser;
        if (!b)
            continue;
        if (!previewsOn) {
            // Remove our previews (and the line break we added before each one).
            QTextDocument* doc = b->document();
            QVector<int>   positions;
            for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
                for (auto fit = block.begin(); !fit.atEnd(); ++fit) {
                    const QTextFragment f = fit.fragment();
                    // 2.4 link previews: a link's media is ChatLinkPreviews' (it gave them back already).
                    if (f.isValid() && !previewKeyOf(f.charFormat()).isEmpty() && !linkdoc::isSlotObject(f.charFormat()))
                        for (int i = 0; i < f.length(); ++i)
                            positions.append(f.position() + i);
                }
            }
            // Back to front, so earlier positions stay valid. The line break insertPreview put after
            // a preview (text followed the link) goes too, otherwise that text would stay on a line
            // of its own and every off/on toggle would add another empty line. The one before it
            // is always ours.
            m_mutating = true;
            for (int i = positions.size() - 1; i >= 0; --i) {
                const int   pos   = positions[i];
                const int   from  = pos > 0 && doc->characterAt(pos - 1) == QChar::LineSeparator ? pos - 1 : pos;
                const int   to    = isOurSeparator(doc, pos + 1) ? pos + 2 : pos + 1;
                QTextCursor c(doc);
                c.setPosition(from);
                c.setPosition(to, QTextCursor::KeepAnchor);
                c.removeSelectedText();
            }
            m_mutating = false;
            // 2.5 zoom: the pictures go from the document's memory and the chat's books too (review fix: a ledger that
            // kept them could never get back under its budget).
            for (const QString& key : qAsConst(it->resourced)) {
                doc->addResource(QTextDocument::ImageResource, QUrl(kScheme + key), QVariant());
                if (it->scaler)
                    it->scaler->forget(kScheme + key);
            }
            it->resourced.clear();
            it->stale.clear();
            it->lookOld.clear();
            it->keptStills.clear(); // 2.7.2
            scan(b); // notes stay hidden
            continue;
        }
        scan(b);
        checkScale(b, true); // 2.5 zoom: Preview size: every chat through its ChatScale (one pass, no jump)
        if (View* view = viewFor(b)) {
            ensurePositions(*view);
            const PreviewStyle style = styleFor(b);
            view->layoutWidth        = style.maxWidth;
            view->layoutDpr          = style.dpr;
            view->layoutDark         = style.dark;
            view->layoutBubbles      = surfacesKey(style);
            view->layoutAccent       = style.accent;
            const QStringList keys   = view->positionsByKey.keys();
            for (const QString& key : keys)
                refreshPreview(b, key, false);
        }
    }
    scheduleVisibilityUpdate();
}

void ChatIntegration::onEntryChanged(const QString& key)
{
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser)
            refreshPreview(it->browser, key, false);
    }
}

void ChatIntegration::onFrameChanged(const QString& key)
{
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (it->browser)
            refreshPreview(it->browser, key, true);
    }
}

void ChatIntegration::scheduleRelayout(QTextBrowser* browser)
{
    View* view = viewFor(browser);
    if (!view)
        return;
    // 2.5 zoom: a new scale (the chat's text size, the column's fit, the display) is ChatScale's one batched,
    // visible-only pass, not the per-key loop below. ChatLayout's restyle after a font change ends up here too.
    if (view->scaler) {
        if (view->scaler->pending())
            return; // the pass that is coming lays everything out
        if (!computeScaleFor(browser).sameAs(view->scale)) {
            view->scaler->request();
            return;
        }
    }
    if (view->relayoutQueued)
        return;
    view->relayoutQueued = true;
    QPointer<QTextBrowser> guard(browser);
    singleShotOwned(200, this, [this, guard] {
        View* v = guard ? viewFor(guard.data()) : nullptr;
        if (!v)
            return;
        v->relayoutQueued = false;
        redrawForLook(guard.data(), false);
    });
}

void ChatIntegration::redrawForLook(QTextBrowser* browser, bool themeChange, const char* when)
{
    View* v = browser ? viewFor(browser) : nullptr;
    if (!v)
        return;
    if (themeChange && v->document != browser->document())
        return; // swapped since: its next scan draws every preview without a picture
#ifdef TSMEDIA_TESTHOOKS
    QElapsedTimer clock;
    clock.start();
#else
    Q_UNUSED(when);
#endif
    // A new width re-lays the previews out; a new device pixel ratio (the window moved to
    // another monitor) or a theme switch re-renders them (sharp, in the chat's new colours).
    const PreviewStyle style    = styleFor(browser);
    const QString      bubbles  = surfacesKey(style); // 2.3: bubbles switched on or off, another skin
    const bool         sameSize = style.maxWidth == v->layoutWidth && style.dpr == v->layoutDpr;
    // Review fix: the theme's accent too (dark mode on or off between two dark backgrounds changes only the play buttons).
    // 2.7.1: a theme change draws them whatever was noted (a picture inserted for the new look in a hidden chat doesn't mean
    // the older ones are).
    if (!themeChange && sameSize && style.dark == v->layoutDark && bubbles == v->layoutBubbles
        && style.accent == v->layoutAccent)
        return;
    v->layoutWidth   = style.maxWidth;
    v->layoutDpr     = style.dpr;
    v->layoutDark    = style.dark;
    v->layoutBubbles = bubbles;
    v->layoutAccent  = style.accent;
    ensurePositions(*v);
    const QStringList keys  = v->positionsByKey.keys();
    int               drawn = 0, kept = 0;
    if (!themeChange && !sameSize) {
        // A new width or ratio: every picture laid out and drawn again now.
        for (const QString& key : keys) {
            refreshPreview(browser, key, false);
            ++drawn;
        }
    } else {
        // 2.7.1: only the look changed. A picture the budget swapped for its blank stays one (it is in stale: drawn for the
        // look it then has when it comes near the view; never at the unload, where no budget is left to keep). The others
        // are drawn without a stand-in for a still that isn't at hand (drawForLook).
        for (const QString& key : keys) {
            if (v->scaler && v->scaler->isSwapped(kScheme + key))
                continue;
            if (drawForLook(browser, *v, key))
                ++drawn;
            else
                ++kept;
        }
    }
    // Every picture is drawn for this look now, or listed in lookOld: nothing waits for the chat's Show (review fix: the
    // relayout timer after a toggle drew a hidden chat already, and its Show drew everything again).
    v->lookPending = false;
    if (m_unloadDraws)
        v->lookOld.clear(); // the unload's one try: what it kept stays as it is
    scheduleVisibilityUpdate();
#ifdef TSMEDIA_TESTHOOKS
    if (when)
        ts3::log(QString::fromLatin1("[test] look: chat %1 drew %2 pictures in %3 ms (%4%5)")
                     .arg(v->number)
                     .arg(drawn)
                     .arg(clock.elapsed())
                     .arg(QLatin1String(when))
                     .arg(kept ? QString::fromLatin1(", %1 kept until their still is at hand").arg(kept) : QString()));
#else
    Q_UNUSED(drawn);
    Q_UNUSED(kept);
#endif
}

bool ChatIntegration::drawForLook(QTextBrowser* browser, View& view, const QString& key)
{
    const Core::StillDecode before = m_core->stillDecode();
    const auto              draw   = [&](Core::StillDecode mode) {
        m_core->setStillDecode(mode);
        const bool drawn = refreshPreview(browser, key, false, true);
        m_core->setStillDecode(before);
        return drawn;
    };
    // 2.7.2 (D1): a picture drawn while dark mode was on, drawn again from the still it was drawn from (a copy: the draw
    // changes the view's list). No decode, no stand-in for that still. 2.7.3 (M3): standIn says whether that was a stand-in
    // (or nothing).
    bool       standIn  = false;
    const auto fromKept = [&] {
        const QVector<KeptStill> kept = view.keptStills.value(key);
        if (kept.isEmpty())
            return false;
        for (const KeptStill& k : kept)
            standIn = standIn || k.standIn;
        m_stillOverride  = &kept;
        const bool drawn = draw(Core::StillDecode::CachedOnly);
        m_stillOverride  = nullptr;
        return drawn;
    };
    if (!m_unloadDraws) {
        // Far from the view of a shown chat (or a hidden one): only what Core has (the rest is drawn when it comes near).
        // Near: what Core has, else the kept still, else as any draw (a slow still on a worker). 2.7.3 (M3): one drawn from a
        // kept stand-in is asked for as any draw too, so its own still comes (Core starts or goes on reading it; a draw
        // that would put a stand-in again keeps this one until the still's entryChanged draws it).
        if (!onScreen(browser, view, key, true))
            return draw(Core::StillDecode::CachedOnly);
        if (draw(Core::StillDecode::CachedOnly))
            return true;
        const bool kept = fromKept();
        if (kept && !standIn)
            return true;
        return draw(Core::StillDecode::Any) || kept;
    }
    // A Disable or Reload: nothing comes back after the unload (no worker's result, no Show). What Core has at hand first,
    // then the kept still (2.7.3 (M3): a stand-in or nothing too, as a Disable with dark mode off leaves such a picture); a
    // picture that needs its still decoded again then (never drawn in dark mode: drawn for a style picked while it was on)
    // gets a cheap decode now, within one budget for the whole unload (only those draws count); a slow one, or any after the
    // budget, keeps its picture. Such a picture is in lookOld by then: the CachedOnly draw just before put it there (Core
    // counted a stand-in: refreshPreview's keepDrawn), whether a toggle's redraw had listed it already or not (2.7.3 review:
    // also a chat hidden since a style was picked while dark mode was on and unloaded before its relayout timer).
    if (draw(Core::StillDecode::CachedOnly) || fromKept())
        return true;
    if (!view.lookOld.contains(key) || m_unloadDecodeNs >= kUnloadDecodeMs * 1000000)
        return false;
    QElapsedTimer clock;
    clock.start();
    const bool drawn = draw(Core::StillDecode::CheapOnly);
    m_unloadDecodeNs += clock.nsecsElapsed();
    return drawn;
}

void ChatIntegration::drawOldLooks(QTextBrowser* browser, View& view, bool near, const char* when)
{
    if (view.lookOld.isEmpty() || view.document != browser->document())
        return;
#ifdef TSMEDIA_TESTHOOKS
    QElapsedTimer clock;
    clock.start();
#else
    Q_UNUSED(when);
#endif
    ensurePositions(view);
    const QSet<QString> old   = view.lookOld;
    int                 drawn = 0, kept = 0;
    for (const QString& key : old) {
        if (!view.positionsByKey.contains(key)) {
            view.lookOld.remove(key);
            continue;
        }
        if (near && !onScreen(browser, view, key, true))
            continue;
        if (drawForLook(browser, view, key))
            ++drawn;
        else
            ++kept;
    }
    if (m_unloadDraws)
        view.lookOld.clear(); // the unload's one try
#ifdef TSMEDIA_TESTHOOKS
    if (when && drawn + kept > 0)
        ts3::log(QString::fromLatin1("[test] look: chat %1 drew %2 pictures in %3 ms (%4, older looks%5)")
                     .arg(view.number)
                     .arg(drawn)
                     .arg(clock.elapsed())
                     .arg(QLatin1String(when))
                     .arg(kept ? QString::fromLatin1(", %1 kept until their still is at hand").arg(kept) : QString()));
#else
    Q_UNUSED(drawn);
    Q_UNUSED(kept);
#endif
}

// ============================================================================================
// Preview geometry
// ============================================================================================

void ChatIntegration::ensurePositions(View& view)
{
    if (view.positionsValid || !view.browser)
        return;
    view.previews.clear();
    view.positionsByKey.clear();
    view.formatSizes.clear();

    QTextDocument* doc = view.browser->document();
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid())
                continue;
            const QTextCharFormat cf  = f.charFormat();
            const QString         key = previewKeyOf(cf);
            if (key.isEmpty())
                continue;
            for (int i = 0; i < f.length(); ++i) {
                view.previews.append({f.position() + i, key});
                view.positionsByKey[key].append(f.position() + i);
            }
            view.formatSizes.insert(key, contentSizeOf(cf.toImageFormat()).toSize());
        }
    }
    indexAlbums(view); // 2.2 album
    view.positionsValid = true;
}

// Viewport rect of the content of the preview object at position; size is its content size
// (contentSizeOf / View::formatSizes), never the padded format size.
QRectF ChatIntegration::previewRect(QTextBrowser* browser, int position, const QSizeF& size) const
{
    QTextDocument*   doc   = browser->document();
    const QTextBlock block = doc->findBlock(position);
    if (!block.isValid())
        return {};
    const QTextLayout* layout = block.layout();
    if (!layout)
        return {};
    const int       rel  = position - block.position();
    const QTextLine line = layout->lineForTextPosition(rel);
    if (!line.isValid())
        return {};

    const QRectF blockRect = doc->documentLayout()->blockBoundingRect(block);
    const qreal  x1        = line.cursorToX(rel);
    const qreal  x2        = line.cursorToX(rel + 1);
    const qreal  left      = qAbs(x2 - x1) > 0.5 ? qMin(x1, x2) : x1;
    // Inline objects sit on the baseline; the content starts below the transparent top gap. 2.5 zoom: size is du,
    // the object and its gaps are du x s (as setObjectSize made them).
    const PreviewScale scale  = scaleOf(browser);
    const QSizeF       object = objectLogicalSize(scale, size.toSize());
    const qreal        top    = qMax(line.y(), line.y() + line.ascent() - object.height()) + kGapTop * scale.s();
    return QRectF(blockRect.left() + left - browser->horizontalScrollBar()->value(), blockRect.top() + top - browser->verticalScrollBar()->value(),
                  object.width(), size.height() * scale.s());
}

ChatIntegration::Hit ChatIntegration::previewAt(QTextBrowser* browser, const QPoint& viewportPos) const
{
    QTextDocument* doc = browser->document();
    const QPointF  docPos(viewportPos.x() + browser->horizontalScrollBar()->value(), viewportPos.y() + browser->verticalScrollBar()->value());
    const int      hit = doc->documentLayout()->hitTest(docPos, Qt::FuzzyHit);
    if (hit < 0)
        return {};

    const int last = doc->characterCount() - 1;
    for (int p : {hit, hit - 1}) {
        if (p < 0 || p + 1 > last)
            continue;
        QTextCursor c(doc);
        c.setPosition(p);
        c.setPosition(p + 1, QTextCursor::KeepAnchor);
        const QTextCharFormat cf  = c.charFormat();
        const QString         key = previewKeyOf(cf);
        if (key.isEmpty())
            continue;
        // The rect of what is drawn: the gaps around it belong to the chat text, not the preview.
        const QSizeF du = contentSizeOf(cf.toImageFormat());
        QRectF       r  = previewRect(browser, p, du);
        if (m_reactions) // 2.2 reactions: the row below the picture is ChatReactions'
            r = m_reactions->pictureRect(browser, key, r);
        if (r.contains(viewportPos)) {
            if (albums::isObjectId(key))
                return albumHit(browser, key, r, viewportPos); // 2.2 album: per tile
            Hit h;
            h.key    = key;
            h.rect   = r;
            h.object = key;
            h.scale  = scaleOf(browser);
            // 2.5 zoom: the picture's du size (without a reaction row), as the art module laid it out.
            h.duSize = m_reactions ? m_reactions->pictureDuSize(browser, key, du.toSize()) : du.toSize();
            return h;
        }
    }
    return {};
}

void ChatIntegration::scheduleVisibilityUpdate()
{
    if (m_visibilityQueued)
        return;
    m_visibilityQueued = true;
    singleShotOwned(30, this, [this] { updateVisibleKeys(); });
}

bool ChatIntegration::onScreen(QTextBrowser* browser, View& view, const QString& key, bool near)
{
    if (!browser->isVisible() || browser->window()->isMinimized())
        return false;
    ensurePositions(view);
    QRectF viewport(browser->viewport()->rect());
    // 2.5 zoom: a picture swapped for its stand-in (the budget) or left stale by a scale pass is drawn again before it
    // is on screen: within kOnScreenMargin (400 px) of the view. 2.7.1: near asks for the same margin.
    if (near || view.stale.contains(key))
        viewport.adjust(0, -400, 0, 400);
    const QSizeF size(view.formatSizes.value(key));
    for (int pos : view.positionsByKey.value(key)) {
        if (previewRect(browser, pos, size).intersects(viewport))
            return true;
    }
    return false;
}

void ChatIntegration::updateVisibleKeys()
{
    m_visibilityQueued = false;
    if (!m_media)
        return;

    QSet<QString> keys;    // on screen in a visible chat
    QSet<QString> present; // in any chat document, seen or not
    bool          settled = true;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        View&         view = it.value();
        QTextBrowser* b    = view.browser;
        if (!b)
            continue;
        ensurePositions(view);
        // A document that was just swapped or changed gets its previews back with the next scan.
        if (view.scanQueued || view.document != b->document()) {
            settled = false;
        } else {
            for (auto pit = view.positionsByKey.constBegin(); pit != view.positionsByKey.constEnd(); ++pit)
                present.insert(pit.key());
        }
        if (!b->isVisible() || b->window()->isMinimized())
            continue;
        // 2.5 zoom: the scale's inputs (TeamSpeak may set the document font directly, a monitor move changes the DPI).
        checkScale(b, false);
        // Moving to a monitor with another scale, or a theme switch that sent no palette or style
        // event, is noticed here (this runs every 300 ms).
        if (!view.previews.isEmpty() && view.layoutDpr > 0 && !view.relayoutQueued && !(view.scaler && view.scaler->pending())) {
            const PreviewStyle style = styleFor(b);
            if (style.dpr != view.layoutDpr || style.dark != view.layoutDark || surfacesKey(style) != view.layoutBubbles || style.accent != view.layoutAccent)
                scheduleRelayout(b);
        }
        const QRectF viewport(b->viewport()->rect());
        for (const PreviewPos& pp : qAsConst(view.previews)) {
            const QRectF r = previewRect(b, pp.position, QSizeF(view.formatSizes.value(pp.key)));
            if (!r.intersects(viewport))
                continue;
            if (albums::isObjectId(pp.key)) // 2.2 album: its tiles on screen (the grid, not its reaction row)
                albumVisibleKeys(b, pp.key, m_reactions ? m_reactions->pictureRect(b, pp.key, r) : r, viewport, &keys);
            else
                keys.insert(pp.key);
        }
        if (!view.stale.isEmpty()) {
            const QSet<QString> stale = view.stale;
            view.stale.clear();
            // 2.7.1: a picture in an older look keeps it rather than show a stand-in (the decode started here draws it).
            // 2.7.2: it is drawn as a redraw for the look draws it (drawForLook: from its kept still when Core has none).
            for (const QString& key : stale) {
                if (!view.lookOld.contains(key))
                    refreshPreview(b, key, true);
                else if (!onScreen(b, view, key))
                    view.stale.insert(key);
                else
                    drawForLook(b, view, key);
            }
        }
        if (view.scaler) // 2.5 zoom: after a scroll ended, the chat's pictures within its budget
            view.scaler->enforceBudget();
    }
    m_media->setVisibleKeys(keys);
    if (settled)
        m_media->setPresentKeys(present);
}

// ============================================================================================
// Input: hover, clicks, context menu, drag & drop, paste
// ============================================================================================

void ChatIntegration::updateCursor(QTextBrowser* browser, bool overPreview, const QPoint& viewportPos, bool actionable)
{
    QWidget* vp = browser->viewport();
    if (overPreview) {
        if (m_cursorOwner != vp) {
            if (m_cursorOwner)
                m_cursorOwner->setCursor(m_savedCursor);
            m_cursorOwner = vp;
            m_savedCursor = vp->cursor().shape() == Qt::PointingHandCursor ? Qt::ArrowCursor : vp->cursor().shape();
        }
        // A preview a click can't help (file deleted, password-protected channel) is not a button.
        const Qt::CursorShape shape = actionable ? Qt::PointingHandCursor : Qt::ArrowCursor;
        if (vp->cursor().shape() != shape)
            vp->setCursor(shape);
        return;
    }
    if (m_cursorOwner != vp)
        return;
    m_cursorOwner = nullptr;
    // After QTextBrowser handled the event: links keep their own pointer cursor.
    QTimer::singleShot(0, this, [vp = QPointer<QWidget>(vp), b = QPointer<QTextBrowser>(browser), viewportPos, shape = m_savedCursor] {
        if (vp && b && b->anchorAt(viewportPos).isEmpty())
            vp->setCursor(shape);
    });
}

// Redraws key with the current hover / pressed look (renderFor reads m_hoverKey and m_pressedKey).
// Videos already repaint on hover through InlineMediaController; a press needs it for them too.
void ChatIntegration::repaintPointerState(QTextBrowser* browser, const QString& key, bool includeVideos)
{
    if (key.isEmpty() || !m_media)
        return;
    const InlineMediaController::Mode mode = m_media->mode(key);
    const bool player = mode == InlineMediaController::Mode::Video || mode == InlineMediaController::Mode::Audio; // 2.2 audio
    if (mode == InlineMediaController::Mode::Still || (includeVideos && player))
        refreshPreview(browser, key, true);
}

// The tooltip of the preview under viewportPos, as rich text (empty: none). Video controls get
// their name ("Pause", "Mute", the time under the pointer on the seek bar), and area is narrowed to
// that control so the tip goes away when the pointer leaves it. Everything else gets the file's
// name and size, plus the full status where the preview shortens it or explains a failure.
// Built from i18n::t / arg() only: QToolTip's label outlives the plugin DLL.
QString ChatIntegration::toolTipText(QTextBrowser* browser, const Hit& hit, const QPointF& viewportPos, QRect* area) const
{
    if (hit.tile >= 0)
        return albumToolTip(hit, area); // 2.2 album
    const MediaEntry* e = m_core->entry(hit.key);
    if (!e)
        return {};
    *area = hit.rect.toAlignedRect();
    if (m_core->isSpoilerHidden(hit.key))
        return spoilerToolTip(); // 2.2 spoiler: no name, size or state

    QString    detail;
    const bool audioCard = m_media && m_media->mode(hit.key) == InlineMediaController::Mode::Audio; // 2.2 audio
    // 2.5: a GIF-like loop is told like a GIF (a click opens the viewer or loads it): never a video's autoplay or
    // default-app texts.
    const bool loop = !audioCard && m_media && e->kind == MediaKind::Video && m_media->mode(hit.key) == InlineMediaController::Mode::Loop;
    if (audioCard) {
        const PlaybackOverlay o      = m_media->overlay(hit.key);
        const PreviewStyle    style  = styleFor(browser);
        const QSize           size   = hit.duSize; // 2.5 zoom: the art module's du
        const QPointF         local  = hit.duAt(viewportPos);
        const VideoZone       zone   = audioZoneAt(*e, o, style, size, local);
        const QString         button = audioZoneToolTip(*e, o, zone, audioSeekFractionAt(*e, o, style, size, local));
        if (!button.isEmpty()) {
            if (!o.busy)
                *area = hit.scale.toLogical(audioZoneRect(*e, o, style, size, local)).translated(hit.rect.topLeft()).toAlignedRect();
            return button;
        }
        detail = audioToolTipDetail(*e, o);
    } else if (e->kind == MediaKind::Video && m_media && !loop) {
        const PlaybackOverlay o = m_media->overlay(hit.key);
        if (o.busy) {
            if (isCheckingShown(*e)) // 2.2 sha
                return i18n::t("%1 Click to cancel autoplay.").arg(checkingText(*e));
            if (isWaitingForUpload(*e)) // 2.3.2
                return i18n::t("%1 Click to cancel autoplay.").arg(waitingForUploadText());
            if (e->state == MediaState::Downloading)
                return i18n::t("Downloading… Click to cancel autoplay.");
            if (e->state == MediaState::Ready)
                return i18n::t("Opening… Click to cancel autoplay.");
            return i18n::t("Waiting to download… Click to cancel autoplay.");
        }
        if (o.controlsVisible && videoStarted(o, !m_media->frame(hit.key).isNull())) {
            const QSize   size   = hit.duSize; // 2.5 zoom: the art module's du
            const QPointF local  = hit.duAt(viewportPos);
            const bool    center = !o.playing;
            *area                = hit.scale.toLogical(videoZoneRect(size, local, center)).translated(hit.rect.topLeft()).toAlignedRect();
            switch (videoZoneAt(size, local, center)) {
            case VideoZone::PlayPause:
                return o.playing ? i18n::t("Pause") : o.ended ? i18n::t("Replay") : i18n::t("Play");
            case VideoZone::Mute:
                return o.muted ? i18n::t("Unmute") : i18n::t("Mute");
            case VideoZone::Expand:
                return i18n::t("Open in viewer");
            case VideoZone::Seek:
                return o.durationMs > 0 ? formatDuration(qRound64(seekFractionAt(size, local) * static_cast<double>(o.durationMs))) : QString();
            case VideoZone::None:
            case VideoZone::Body:
                break;
            }
            return {};
        }
        if (o.playing)
            return {}; // the picture itself: no tip over a playing video
        if (o.externalOnly)
            detail = i18n::t("Windows can't play this video here, so it opens in your default app.");
    }

    if (audioCard) {
        // 2.2 audio: detail set above (a click on the card plays it: no "Click to open")
    } else if (e->state == MediaState::Failed) {
        detail = e->errorText.isEmpty() ? downloadErrorText(e->error) : e->errorText;
        if (isRetryableDownload(*e))
            detail += QLatin1Char(' ') + i18n::t("Click to retry.");
    } else if (loop) {
        detail = loopToolTipDetail(*e);
    } else if (e->kind != MediaKind::Video) {
        // Pictures shown inline need no status; cards (and pictures still on their way) get theirs
        // in full, since the card may have shortened it.
        const PreviewStyle style   = styleFor(browser);
        const bool         picture = isPreviewableImage(e->kind);
        const MediaStill   shown   = picture && e->state == MediaState::Ready ? m_core->still(hit.key, stillPixelsFor(*e, style)) : MediaStill();
        // 2.5: a file that is no picture by its bytes shows the file card (renderPreview), never its blurhash.
        const bool cannotPreview = picture && e->state == MediaState::Ready && (shown.source == MediaStill::None || shown.notAPicture);
        const bool revealOnly = !picture && e->state == MediaState::Ready && m_core->isUnsafeToOpen(hit.key);
        if (revealOnly)
            detail = i18n::t("Programs and scripts from chat aren't opened directly. Click to show the file in its folder.");
        else if (!picture || e->state != MediaState::Ready || cannotPreview)
            detail = previewStatusText(*e, cannotPreview);
    }
    // 2.2 data saver: why it waits for a click.
    if (e->state == MediaState::Idle && e->heldByDataSaver && !e->tooLargeForAuto)
        detail = i18n::t("Data saver is on for this server. Click to load.");

    // The name comes from someone else's chat link: shown as plain text (escaped, since a tool tip
    // would interpret markup), without bidi/control characters.
    QString name = isVoiceCard(*e) ? voiceToolTipName(*e) : displayNameFor(e->link); // 2.2 voice: "Voice message · 0:12"
    if (e->link.size)
        name += QStringLiteral(" · ") + formatSize(e->link.size);
    QString text = QStringLiteral("<div style='white-space:pre'>%1</div>").arg(name.toHtmlEscaped());
    if (!detail.isEmpty())
        text += QStringLiteral("<div>%1</div>").arg(detail.toHtmlEscaped());
    return text;
}

void ChatIntegration::activate(const Hit& hit, const QPointF& viewportPos, bool controlsVisible)
{
    if (hit.tile >= 0) {
        activateAlbumTile(hit); // 2.2 album: tiles open the viewer, videos never play inside one
        return;
    }
    const MediaEntry* e = m_core->entry(hit.key);
    if (!e)
        return;
    const QString key = hit.key;
    if (m_core->isSpoilerHidden(key)) { // 2.2 spoiler: the first click only reveals (no download, playback or viewer)
        revealSpoiler(key);
        return;
    }

    // 2.2 audio: the card plays inline; its controls are always shown, so the zone is taken as is.
    if (m_media && m_media->mode(key) == InlineMediaController::Mode::Audio) {
        QTextBrowser* browser = m_pressBrowser ? m_pressBrowser.data() : m_lastBrowser.data(); // the chat the click was in
        if (!browser)
            return;
        const PlaybackOverlay o     = m_media->overlay(key);
        const PreviewStyle    style = styleFor(browser);
        const QSize           size  = hit.duSize; // 2.5 zoom: du
        const QPointF         local = hit.duAt(viewportPos);
        m_media->click(key, audioZoneAt(*e, o, style, size, local), audioSeekFractionAt(*e, o, style, size, local));
        return;
    }

    // 2.5: a looping link video is clicked like a GIF: the viewer (it loops there, muted).
    if (m_media && m_media->mode(key) == InlineMediaController::Mode::Loop) {
        if (e->state == MediaState::Ready)
            QMetaObject::invokeMethod(this, [this, key] { openViewer(key); }, Qt::QueuedConnection); // outside the event filter
        else
            m_core->download(key, true);
        return;
    }

    if (e->kind == MediaKind::Video) {
        if (!m_media)
            return;
        const QSize   size  = hit.duSize; // 2.5 zoom: du
        const QPointF local = hit.duAt(viewportPos);
        // Hidden controls cannot be aimed at: a click anywhere on the picture just toggles playback
        // (also on the seek bar's band). controlsVisible is the state when the button went down.
        VideoZone zone = videoZoneAt(size, local, !m_media->overlay(key).playing);
        if (!controlsVisible)
            zone = VideoZone::Body;
        m_media->click(key, zone, seekFractionAt(size, local));
        return;
    }

    if (!isPreviewActionable(*e))
        return; // deleted from the server / password-protected channel: retrying can't help

    switch (e->state) {
    case MediaState::Ready:
        if (isPreviewableImage(e->kind))
            QTimer::singleShot(0, this, [this, key] { openViewer(key); }); // outside the event filter
        else
            m_core->openExternally(key);
        break;
    case MediaState::Failed:
        // "Click to retry": pictures show up inline again, files open once they are there.
        if (isPreviewableImage(e->kind))
            m_core->retry(key);
        else
            m_core->download(key, true);
        break;
    case MediaState::Idle:
    case MediaState::Queued:
    case MediaState::Downloading:
        m_core->download(key, true); // opens (viewer / default app) when finished
        break;
    }
}

void ChatIntegration::openKey(const QString& key)
{
    const MediaEntry* e = m_core->entry(key);
    if (!e)
        return;
    if (isMediaKind(e->kind))
        openViewer(key); // the viewer downloads what is missing
    else if (e->state == MediaState::Ready)
        m_core->openExternally(key);
    else
        m_core->download(key, true);
}

void ChatIntegration::onOpenRequested(const QString& key)
{
    const MediaEntry* e = m_core->entry(key);
    if (!e)
        return;
    if (isMediaKind(e->kind))
        openViewer(key);
    else
        m_core->openExternally(key);
}

void ChatIntegration::openViewer(const QString& key)
{
    if (!m_core->entry(key))
        return;

    auto holds = [this, &key](QTextBrowser* b) {
        View* v = viewFor(b);
        if (!v || !v->browser)
            return false;
        ensurePositions(*v);
        return v->positionsByKey.contains(key) || v->albumsByKey.contains(key); // 2.2 album
    };
    QTextBrowser* source = nullptr;
    if (holds(m_lastBrowser.data()))
        source = m_lastBrowser.data();
    else if (holds(visibleChatBrowser()))
        source = visibleChatBrowser();
    else {
        for (auto it = m_views.begin(); it != m_views.end() && !source; ++it) {
            if (holds(it->browser.data()))
                source = it->browser.data();
        }
    }

    // Gallery: every previewable media of that chat, in document order.
    QStringList keys;
    if (View* v = viewFor(source)) {
        QSet<QString> seen;
        for (const PreviewPos& pp : qAsConst(v->previews)) {
            // 2.2 album: a grid adds its items in grid order, the ones behind "+N" too.
            const QStringList shown = albums::isObjectId(pp.key) ? albumKeysOf(pp.key) : QStringList{pp.key};
            for (const QString& k : shown) {
                if (k.isEmpty() || seen.contains(k))
                    continue;
                seen.insert(k);
                const MediaEntry* e = m_core->entry(k);
                if (e && isMediaKind(e->kind))
                    keys.append(k);
            }
        }
    }
    int index = keys.indexOf(key);
    if (index < 0) {
        keys  = QStringList{key};
        index = 0;
    }
    if (!m_media) {
        MediaViewer::open(m_core, keys, index);
        return;
    }
    // 2.2 audio: an audio card keeps playing while pictures are viewed; the viewer's own playback
    // pauses it (playbackStarted below).
    m_media->pauseVideos();
    // The viewer starts with the chat's session mute, and the inline players follow what the user
    // changes there. Only one thing plays at a time: playback starting in the viewer pauses the inline
    // players, and an inline video starting pauses the viewer (see start()).
    if (MediaViewer* viewer = MediaViewer::open(m_core, keys, index, m_media->isMuted())) {
        m_viewer = viewer;
        connect(viewer, &MediaViewer::mutedChanged, m_media, &InlineMediaController::setMuted, Qt::UniqueConnection);
        connect(viewer, &MediaViewer::playbackStarted, m_media, &InlineMediaController::pauseAll, Qt::UniqueConnection);
        connect(viewer, &MediaViewer::playbackStarted, this, &ChatIntegration::playbackStarted, Qt::UniqueConnection); // 2.2 voice
    }
}

bool ChatIntegration::copyImage(const QString& key, QString* feedback)
{
    const MediaEntry* e = m_core->entry(key);
    if (!e || e->state != MediaState::Ready || !isPreviewableImage(e->kind))
        return false;
    // 2.5: decoded by its bytes only (safeimage.h).
    const std::unique_ptr<QImageReader> safe   = safeimage::reader(e->localPath, safeimage::Source::Peer);
    QImageReader&                       reader = *safe;
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (size.isValid() && static_cast<qint64>(size.width()) * size.height() > kMaxCopyPixels) {
        *feedback = i18n::t("This image is too large to copy. Open it in your default app and copy it from there.");
        return false;
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        *feedback = i18n::t("Couldn't copy this image. Use Save as… instead.");
        return false;
    }
    QGuiApplication::clipboard()->setImage(image);
    *feedback = i18n::t("Image copied");
    return true;
}

// Copy and save confirmations next to the pointer. Not a QStringLiteral: QToolTip's label is a
// process-wide widget that outlives the plugin.
void ChatIntegration::showFeedback(QWidget* widget, const QString& text, bool error) const
{
    if (text.isEmpty())
        return;
    QToolTip::showText(QCursor::pos(), text, widget, QRect(), error ? qMax(4000, ui::notificationDurationMs()) : 1800);
}

void ChatIntegration::showContextMenu(QTextBrowser* browser, const QString& key, const QPoint& globalPos, const QString& album)
{
    const MediaEntry* e = m_core->entry(key);
    if (!e)
        return;
    if (m_core->isSpoilerHidden(key)) { // 2.2 spoiler: "Reveal spoiler", nothing that shows the content
        showSpoilerMenu(browser, key, globalPos, album);
        return;
    }
    const bool albumTile = !album.isEmpty(); // 2.2 album
    const bool ready = e->state == MediaState::Ready;
    const bool media = isMediaKind(e->kind);
    // Deleted from the server or in a password-protected channel: nothing here can get the file
    // (a click on the preview does nothing either).
    const bool gone = !isPreviewActionable(*e);
    // Programs and scripts from the chat are never run: "Open" would only show them in their folder.
    const bool unsafe = !media && m_core->isUnsafeToOpen(key);

    auto* menu = new QMenu(browser);
    menu->setObjectName(QStringLiteral("tsmediaPreviewMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setLayoutDirection(Qt::LeftToRight);
    QPointer<QTextBrowser> guard(browser);
    auto viewport = [guard]() -> QWidget* { return guard ? guard->viewport() : nullptr; };
    QAction* primary  = nullptr; // what a click on the preview does; Windows shows it in bold
    bool     external = false;   // a video Windows can't play inline: its primary item opens the default app

    // The preview's own state: playback, or getting the file.
    if (gone) {
        menu->addAction(downloadErrorTitle(e->error))->setEnabled(false);
    } else {
        if (e->kind == MediaKind::Video && m_media && !albumTile) { // 2.2 album: tiles open in the viewer
            const PlaybackOverlay o      = m_media->overlay(key);
            const bool            active = o.playing || o.ended || o.positionMs > 0;
            // The click hands such a video to the default app, as its preview says ("Opens in default app").
            external = o.externalOnly && !o.playing;
            primary  = menu->addAction(o.playing ? i18n::t("&Pause") : external ? i18n::t("Open in &default app") : i18n::t("&Play"), this, [this, key] {
                if (m_media)
                    m_media->click(key, VideoZone::PlayPause, 0.0);
            });
            if (active) {
                menu->addAction(o.muted ? i18n::t("Un&mute") : i18n::t("&Mute"), this, [this, key] {
                    if (!m_media)
                        return;
                    // The player may have been closed meanwhile; Mute must never start playback.
                    const PlaybackOverlay now = m_media->overlay(key);
                    if (now.playing || now.ended || now.positionMs > 0)
                        m_media->click(key, VideoZone::Mute, 0.0);
                });
            }
        } else if (m_media && m_media->mode(key) == InlineMediaController::Mode::Audio) { // 2.2 audio
            const PlaybackOverlay o = m_media->overlay(key);
            external                = o.externalOnly && !o.playing;
            primary = menu->addAction(o.playing ? i18n::t("&Pause") : external ? i18n::t("Open in &default app") : o.ended ? i18n::t("&Replay") : i18n::t("&Play"),
                                      this, [this, key] {
                                          if (m_media)
                                              m_media->click(key, VideoZone::PlayPause, 0.0);
                                      });
        }
        QAction* fetch = nullptr;
        if (e->state == MediaState::Idle)
            fetch = menu->addAction(i18n::t("&Download"), this, [this, key] { m_core->download(key, false); });
        else if (isRetryableDownload(*e))
            fetch = menu->addAction(i18n::t("&Retry download"), this, [this, key] { m_core->retry(key); });
        if (!primary)
            primary = fetch;
    }
    menu->addSeparator(); // separators at the start or end of a menu are not shown

    // Opening it.
    if (!gone && !unsafe) {
        QAction* open = menu->addAction(i18n::t("&Open"), this, [this, key] { openKey(key); });
        if (!primary || albumTile) // 2.2 album: what a click on a tile does
            primary = open;
    }
    if (media && ready && !external)
        menu->addAction(i18n::t("Open &with default app"), this, [this, key] { m_core->openExternally(key); });
    if (ready) {
        QAction* reveal = menu->addAction(i18n::t("Show in &folder"), this, [this, key] { m_core->revealInFolder(key); });
        if (!primary && unsafe)
            primary = reveal;
    }
    // 2.4 link previews: a web link's media: Open in browser, Hide preview; "Copy link" copies the web address.
    QUrl                webUrl;
    linkpreview::Target webTarget; // 2.5 GIFs
    if (m_links && !albumTile)
        m_links->addMediaMenu(menu, browser, key, browser->viewport()->mapFromGlobal(globalPos), &webUrl, &webTarget);
    menu->addSeparator();

    // Keeping or passing it on. No Ctrl+C / Ctrl+S hints: in the chat those keys act on the text selection.
    if (ready) {
        menu->addAction(i18n::t("&Save as…"), this, [this, key, guard, viewport] {
            const QString saved = m_core->saveAs(key, guard ? guard->window() : mainWindow());
            if (!saved.isEmpty())
                showFeedback(viewport(), ui::savedToText(saved), false);
        });
        // 2.2 drag-out: the keyboard / single-pointer way to put the file into a folder or an app.
        menu->addAction(i18n::t("Copy fil&e"), this, [this, key, viewport] {
            QString    feedback;
            const bool ok = filedrag::copyToClipboard(m_core, key, &feedback); // refuses a covered spoiler
            showFeedback(viewport(), feedback, !ok);
        });
    }
    addGifMenu(menu, key, webUrl, webTarget, viewport); // 2.5 GIFs: Save to GIFs, right after Save as
    if (ready && isPreviewableImage(e->kind)) {
        menu->addAction(i18n::t("&Copy image"), this, [this, key, viewport] {
            QString    feedback;
            const bool ok = copyImage(key, &feedback);
            showFeedback(viewport(), feedback, !ok);
        });
    }
    menu->addAction(i18n::t("Copy &link"), this, [this, key, viewport, webUrl] {
        if (webUrl.isValid()) { // 2.4 link previews
            QGuiApplication::clipboard()->setText(webUrl.toString(QUrl::FullyEncoded));
            showFeedback(viewport(), i18n::t("Link copied"), false);
        } else if (const MediaEntry* entry = m_core->entry(key)) {
            QGuiApplication::clipboard()->setText(entry->link.toUrl());
            showFeedback(viewport(), i18n::t("Link copied"), false);
        }
    });
    // 2.2 sha: both checksums and the file, for whoever looks into it (the sender, a server admin).
    if (e->state == MediaState::Failed && e->error == MediaError::Mismatch) {
        menu->addAction(i18n::t("Copy &details"), this, [this, key, viewport] {
            if (const MediaEntry* entry = m_core->entry(key)) {
                QGuiApplication::clipboard()->setText(fileverify::mismatchDetails(entry->link.sha256, entry->check.received, entry->link.remoteFile()));
                showFeedback(viewport(), i18n::t("Details copied"), false);
            }
        });
    }
    addHideSpoilerAction(menu, key); // 2.2 spoiler
    if (m_reactions) // 2.2 reactions: "Add reaction", the way without hover (an album's tile: the album's)
        m_reactions->addMenu(menu, browser, albumTile ? album : key);
    if (m_replies) // 2.2 reply: "Reply" / "View N replies" for the message the preview is in, at the top
        m_replies->addPreviewMenu(menu, browser);

    if (primary)
        menu->setDefaultAction(primary);
    menu->popup(globalPos);
}

// ============================================================================================
// Sending: drag & drop, paste, file picker
// ============================================================================================

namespace {

QString dot()
{
    return QStringLiteral(" · ");
}

QFont scaledFont(const QFont& base, qreal factor)
{
    QFont font(base);
    if (base.pixelSize() > 0)
        font.setPixelSize(qMax(1, qRound(base.pixelSize() * factor)));
    else
        font.setPointSizeF(qMax(1.0, (base.pointSizeF() > 0 ? base.pointSizeF() : 9.0) * factor));
    return font;
}

// An arrow going up out of a tray, in the stroke style of the other plugin glyphs.
void drawUploadGlyph(QPainter& p, const QRectF& box, const QColor& color)
{
    const qreal s  = box.width();
    const qreal cx = box.center().x();
    p.setPen(QPen(color, s * 0.08, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(cx, box.top() + s * 0.12), QPointF(cx, box.top() + s * 0.64));
    QPainterPath head;
    head.moveTo(cx - s * 0.22, box.top() + s * 0.34);
    head.lineTo(cx, box.top() + s * 0.12);
    head.lineTo(cx + s * 0.22, box.top() + s * 0.34);
    p.drawPath(head);
    QPainterPath tray;
    tray.moveTo(box.left() + s * 0.14, box.top() + s * 0.62);
    tray.lineTo(box.left() + s * 0.14, box.top() + s * 0.86);
    tray.lineTo(box.right() - s * 0.14, box.top() + s * 0.86);
    tray.lineTo(box.right() - s * 0.14, box.top() + s * 0.62);
    p.drawPath(tray);
}

void drawBlockedGlyph(QPainter& p, const QRectF& box, const QColor& color)
{
    const qreal s  = box.width();
    const qreal cx = box.center().x();
    p.setPen(QPen(color, s * 0.08));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(box.adjusted(s * 0.08, s * 0.08, -s * 0.08, -s * 0.08));
    p.setPen(QPen(color, s * 0.09, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(cx, box.top() + s * 0.30), QPointF(cx, box.top() + s * 0.54));
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QPointF(cx, box.top() + s * 0.70), s * 0.055, s * 0.055);
}

// Shown over a chat while files are dragged onto it: it says where they go, what the drop does (2.2:
// open the send window or send right away) and how to do the other, or why nothing can be sent there.
// Takes no mouse or drag events itself.
class DropOverlay : public QWidget
{
  public:
    explicit DropOverlay(QWidget* parent)
        : QWidget(parent)
    {
        // Swept at plugin shutdown like our other widgets. fromLatin1: it lives in TeamSpeak's chat widget.
        setObjectName(QString::fromLatin1("tsmediaDropOverlay"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        setLayoutDirection(Qt::LeftToRight);
    }

    void setContent(bool dark, bool blocked, const QString& title, const QString& subtitle, const QString& hint)
    {
        m_dark     = dark;
        m_blocked  = blocked;
        m_title    = title;
        m_subtitle = subtitle;
        m_hint     = hint;
        update();
    }

    QFont titleFont() const
    {
        QFont font = scaledFont(this->font(), 1.25);
        font.setWeight(QFont::DemiBold);
        return font;
    }

    qreal textWidth() const { return qMax(0.0, width() - 2.0 * kInset - 24.0); }

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        // Opaque enough that the text keeps 4.5:1 over any picture in the chat.
        p.fillRect(rect(), m_dark ? QColor(30, 31, 34, 225) : QColor(255, 255, 255, 230));
        const QColor accent = m_blocked ? (m_dark ? QColor(0xfa, 0x77, 0x7c) : QColor(0xc4, 0x28, 0x2d))
                                        : (m_dark ? QColor(0x94, 0x9c, 0xf7) : QColor(0x47, 0x52, 0xc4));
        const QColor text   = m_dark ? QColor(0xf2, 0xf3, 0xf5) : QColor(0x06, 0x06, 0x07);
        const QColor muted  = m_dark ? QColor(0xb5, 0xba, 0xc1) : QColor(0x5c, 0x5e, 0x66);

        const QRectF frame = QRectF(rect()).adjusted(kInset, kInset, -kInset, -kInset);
        if (frame.width() < 48 || frame.height() < 48)
            return;
        QPen border(accent, 2.0, Qt::DashLine);
        border.setDashPattern({4.0, 3.0});
        p.setPen(border);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(frame, 8, 8);

        const QFont         bodyFont = font();
        const QFont         headFont = titleFont();
        const QFont         hintFont = scaledFont(bodyFont, 0.9);
        const QFontMetricsF tfm(headFont), bfm(bodyFont), hfm(hintFont);
        const qreal         textW    = textWidth();
        const qreal         glyph    = 28.0;
        const int           wrap     = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;
        // The subtitle (a target name or a reason) may take two lines; everything is centred as a block.
        const qreal subH  = qMin(bfm.boundingRect(QRectF(0, 0, textW, 1000), wrap, m_subtitle).height(), bfm.lineSpacing() * 2.0 + 1.0);
        // 2.2 compose: the hint (what the drop does, Ctrl and Shift) may take two lines as well.
        const qreal hintH = m_hint.isEmpty() ? 0.0 : qMin(hfm.boundingRect(QRectF(0, 0, textW, 1000), wrap, m_hint).height(), hfm.lineSpacing() * 2.0 + 1.0);
        const qreal total = glyph + 10 + tfm.height() + 4 + subH + (m_hint.isEmpty() ? 0.0 : 8 + hintH);
        const qreal left  = frame.left() + 12;
        qreal       y     = qMax(frame.top() + 8, frame.center().y() - total / 2);

        const QRectF glyphBox(frame.center().x() - glyph / 2, y, glyph, glyph);
        if (m_blocked)
            drawBlockedGlyph(p, glyphBox, accent);
        else
            drawUploadGlyph(p, glyphBox, accent);
        y += glyph + 10;
        p.setFont(headFont);
        p.setPen(text);
        p.drawText(QRectF(left, y, textW, tfm.height()), Qt::AlignCenter, tfm.elidedText(m_title, Qt::ElideRight, textW));
        y += tfm.height() + 4;
        p.setFont(bodyFont);
        p.setPen(muted);
        p.drawText(QRectF(left, y, textW, subH), wrap, m_subtitle);
        y += subH;
        if (!m_hint.isEmpty()) {
            y += 8;
            p.setFont(hintFont);
            p.drawText(QRectF(left, y, textW, hintH), wrap, m_hint);
        }
    }

  private:
    static constexpr qreal kInset = 12.0;

    bool    m_dark    = false;
    bool    m_blocked = false;
    QString m_title;
    QString m_subtitle;
    QString m_hint;
};

} // namespace

bool ChatIntegration::acceptsDrop(const QMimeData* mime) const
{
    if (!mime || filedrag::isOwn(mime)) // 2.2 drag-out: our own drags are never sent again
        return false;
    for (const QString& format : mime->formats()) {
        // Drags from TeamSpeak's own file browser keep their native behaviour.
        if (format.contains(QLatin1String("ts3"), Qt::CaseInsensitive))
            return false;
    }
    if (mime->hasUrls()) {
        const auto urls = mime->urls();
        if (urls.isEmpty())
            return false;
        for (const QUrl& url : urls) {
            if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile())
                return false;
        }
        return true;
    }
    return mime->hasImage();
}

void ChatIntegration::sendMime(const QMimeData* mime, const ChatTarget& target)
{
    if (mime->hasUrls()) {
        // 2.2 reply: files dropped while a reply is being written go out as that reply.
        SendRequest request;
        request.target    = target;
        request.replyLead = m_replies ? m_replies->leadFor(target) : QString();
        for (const QUrl& url : mime->urls()) {
            SendItem item;
            item.path = url.toLocalFile();
            request.items.append(item);
        }
        if (m_core->send(request) != 0 && m_replies && !request.replyLead.isEmpty())
            m_replies->sentWithFiles(target);
    } else if (mime->hasImage()) {
        m_core->uploadImage(qvariant_cast<QImage>(mime->imageData()), target);
    }
}

ChatIntegration::Hit ChatIntegration::updateHoverAt(QTextBrowser* browser, const QPointF& viewportPos, bool moved, VideoZone* zoneOut)
{
    const QPoint      pos   = viewportPos.toPoint();
    const Hit         hit   = previewAt(browser, pos);
    const MediaEntry* entry   = hit.key.isEmpty() ? nullptr : m_core->entry(hit.key);
    const bool        covered = !hit.key.isEmpty() && m_core->isSpoilerHidden(hit.key); // 2.2 spoiler: no controls, always a button
    VideoZone         zone    = VideoZone::None;
    if (!hit.key.isEmpty()) {
        const InlineMediaController::Mode mode = m_media->mode(hit.key);
        if (covered || hit.tile >= 0) // 2.2 album: tiles have no controls
            zone = VideoZone::Body;
        else if (mode == InlineMediaController::Mode::Video)
            zone = videoZoneAt(hit.duSize, hit.duAt(viewportPos), !m_media->overlay(hit.key).playing); // 2.5 zoom: du
        else if (mode == InlineMediaController::Mode::Audio && entry) // 2.2 audio
            zone = audioZoneAt(*entry, m_media->overlay(hit.key), styleFor(browser), hit.duSize, hit.duAt(viewportPos));
        else
            zone = VideoZone::Body;
    }
    // 2.2 album: hover per tile, in the chat it is hovered in (a grid can be in several).
    if (hit.object != m_hoverObject || hit.tile != m_hoverTile || (!hit.object.isEmpty() && browser != m_hoverObjectIn)) {
        const QString                left   = m_hoverObject;
        const QPointer<QTextBrowser> leftIn = m_hoverObjectIn;
        m_hoverObject                       = hit.object;
        m_hoverTile                         = hit.tile;
        m_hoverObjectIn                     = hit.object.isEmpty() ? nullptr : browser;
        if (albums::isObjectId(left) && leftIn)
            refreshPreview(leftIn, left, true);
        if (albums::isObjectId(hit.object))
            refreshPreview(browser, hit.object, true);
    }
    const bool otherPreview = hit.key != m_hoverKey || (!hit.key.isEmpty() && browser != m_hoverBrowser);
    const bool changed      = otherPreview || zone != m_hoverZone;
    if (otherPreview) {
        // The look belongs to one chat: the same file shown in another one keeps its normal look.
        const QString                left   = m_hoverKey;
        const QPointer<QTextBrowser> leftIn = m_hoverBrowser;
        m_hoverKey                          = hit.key;
        m_hoverBrowser                      = hit.key.isEmpty() ? nullptr : browser;
        if (leftIn)
            repaintPointerState(leftIn, left, false);
        repaintPointerState(browser, hit.key, false);
    }
    m_hoverZone = zone;
    // A move keeps the video controls shown for a while; a scroll under a still pointer must not, or
    // they would stay over a video that moved away.
    if (moved || changed)
        m_media->hover(hit.key, zone);
    updateCursor(browser, !hit.key.isEmpty(), pos, !entry || covered || isPreviewActionable(*entry));
    if (zoneOut)
        *zoneOut = zone;
    return hit;
}

bool ChatIntegration::eventFilter(QObject* watched, QEvent* event)
{
    // 2.7 (R-DEF-1): a key in a chat input (sending a message makes TeamSpeak scroll to the end): no load hold pulls a
    // reader back after that. Only while some hold is active.
    if (m_activeHolds > 0 && event->type() == QEvent::KeyPress) {
        for (const QPointer<QWidget>& input : qAsConst(m_inputs)) {
            const auto* area = qobject_cast<const QAbstractScrollArea*>(input.data());
            if (input && (watched == input.data() || (area && watched == area->viewport()))) {
                endLoadHolds();
                break;
            }
        }
    }
    const Settings& s = Settings::instance();
    // 2.2 reply: first, so it sees every context menu (it only notes where, the menus open as before).
    if (m_replies && m_replies->filterEvent(watched, event))
        return true;
    // 2.7 F1: a click on a text spoiler's bar reveals it (taken before TeamSpeak starts a selection there).
    if (m_textSpoilers && m_textSpoilers->filterEvent(watched, event))
        return true;
    // Chat redesign: pictures and what goes under the text before the chat paints, hover, the action bar,
    // a Cozy head's reply row (taken before TeamSpeak's link click).
    if (m_layout && m_layout->filterEvent(watched, event))
        return true;
    if (filterOwnLink(watched, event)) // 2.3.4: the newer-version hint's "Check for updates"
        return true;
    if (m_polls && m_polls->filterEvent(watched, event)) // 2.3 poll: the cards' options and buttons
        return true;
    if (m_links && m_links->filterEvent(watched, event)) // 2.4 link previews: the cards under web links
        return true;
    if (m_reactions && m_reactions->filterEvent(watched, event)) // 2.2 reactions: pills, add button
        return true;
    if (m_textReactions && m_textReactions->filterEvent(watched, event)) // 2.3 text reactions: the rows under messages
        return true;
    // 2.2 audio: the seek position under the pointer, on a video player or an audio card.
    auto seekFraction = [this](QTextBrowser* browser, const QString& key, const QSize& size, const QPointF& local) {
        if (m_media && m_media->mode(key) == InlineMediaController::Mode::Audio) {
            if (const MediaEntry* e = m_core->entry(key))
                return audioSeekFractionAt(*e, m_media->overlay(key), styleFor(browser), size, local);
        }
        return seekFractionAt(size, local);
    };

    switch (event->type()) {
    case QEvent::MouseMove: {
        QTextBrowser* browser = browserForViewport(watched);
        if (!browser || !m_media)
            break;
        auto* me = static_cast<QMouseEvent*>(event);
        if (m_seeking) {
            if ((me->buttons() & Qt::LeftButton) && m_pressBrowser == browser) {
                const qint64 now = QDateTime::currentMSecsSinceEpoch();
                if (now - m_lastSeekMs >= 60) {
                    m_lastSeekMs           = now;
                    const double fraction  = seekFraction(browser, m_pressedKey, m_pressDuSize, m_pressScale.toDu(me->localPos() - m_pressRect.topLeft()));
                    m_media->click(m_pressedKey, VideoZone::Seek, fraction);
                    // The time being sought to follows the pointer (hidden again by the release).
                    const qint64 duration = m_media->overlay(m_pressedKey).durationMs;
                    if (duration > 0)
                        QToolTip::showText(me->globalPos(), formatDuration(qRound64(fraction * static_cast<double>(duration))), browser->viewport());
                }
                return true;
            }
            m_seeking = false;
        }
        // 2.2 drag-out: a press on a preview that moves far enough drags its file out of the chat (the
        // pending click is canceled). Not from video controls that were visible at the press, nor from an
        // audio card's play button or seek bar.
        // Synchronous, like QAbstractItemView::startDrag: Windows' drag loop starts while the button
        // is still down. Chat updates run inside it, so nothing from before is used afterwards.
        if (!m_pressedKey.isEmpty() && (me->buttons() & Qt::LeftButton) && m_pressBrowser == browser
            && (me->pos() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
            const QString key   = m_pressedKey;
            bool          drags = !m_core->isSpoilerHidden(key); // 2.2 spoiler: a covered file is never dragged out
            const InlineMediaController::Mode pressMode = m_media->mode(key);
            if (!drags) {
                // stays a click: the release reveals it
            } else if (m_pressControlsVisible && pressMode == InlineMediaController::Mode::Video) {
                const VideoZone zone = videoZoneAt(m_pressDuSize, m_pressScale.toDu(QPointF(m_pressPos) - m_pressRect.topLeft()), !m_media->overlay(key).playing);
                drags                = zone == VideoZone::Body || zone == VideoZone::None;
            } else if (pressMode == InlineMediaController::Mode::Audio) { // 2.2 audio
                const MediaEntry* pressed = m_core->entry(key);
                const VideoZone   zone    = pressed ? audioZoneAt(*pressed, m_media->overlay(key), styleFor(browser), m_pressDuSize,
                                                                  m_pressScale.toDu(QPointF(m_pressPos) - m_pressRect.topLeft()))
                                                    : VideoZone::None;
                drags                     = zone == VideoZone::Body || zone == VideoZone::None;
            }
            if (drags) {
                const QString pressedObject = m_pressedObject; // 2.2 album: a tile drags its own file
                m_pressedKey.clear();
                m_pressedObject.clear();
                m_pressedTile = -1;
                if (albums::isObjectId(pressedObject))
                    refreshPreview(browser, pressedObject, true);
                else
                    repaintPointerState(browser, key, true);
                const QSizeF  box = m_pressRect.size();
                const QPointF fraction(box.width() > 0 ? (m_pressPos.x() - m_pressRect.left()) / box.width() : 0.5,
                                       box.height() > 0 ? (m_pressPos.y() - m_pressRect.top()) / box.height() : 0.5);
                const QPointer<QTextBrowser> guard(browser);
                const filedrag::Result       result = filedrag::start(m_core, key, this, fraction, browser->devicePixelRatioF(), styleFor(browser).font);
                // Not downloaded yet: the download started; "Drag it again when it's ready".
                if (!result.message.isEmpty() && guard)
                    QToolTip::showText(QCursor::pos(), result.message, guard->viewport(), QRect(), result.error ? qMax(4000, ui::notificationDurationMs()) : 2500);
                return true;
            }
        }
        VideoZone zone = VideoZone::None;
        const Hit hit  = updateHoverAt(browser, me->localPos(), true, &zone);
        // The seek bar's tip shows the time under the pointer: keep it current while it is shown.
        if (zone == VideoZone::Seek && QToolTip::isVisible()) {
            QRect         area;
            const QString tip = toolTipText(browser, hit, me->localPos(), &area);
            if (!tip.isEmpty())
                QToolTip::showText(me->globalPos(), tip, browser->viewport(), area);
        }
        if (!hit.key.isEmpty() && me->buttons() == Qt::NoButton)
            return true; // our cursor, not QTextBrowser's link hover handling
        break;
    }

    case QEvent::Leave: {
        QTextBrowser* browser = browserForViewport(watched);
        if (!browser)
            break;
        if (!m_hoverKey.isEmpty() && m_media) {
            const QString                left   = m_hoverKey;
            const QPointer<QTextBrowser> leftIn = m_hoverBrowser;
            m_hoverKey.clear();
            m_hoverBrowser = nullptr;
            m_hoverZone    = VideoZone::None;
            m_media->hover(QString(), VideoZone::None);
            if (leftIn)
                repaintPointerState(leftIn, left, false);
        }
        if (!m_hoverObject.isEmpty()) { // 2.2 album
            const QString                left   = m_hoverObject;
            const QPointer<QTextBrowser> leftIn = m_hoverObjectIn;
            m_hoverObject.clear();
            m_hoverTile     = -1;
            m_hoverObjectIn = nullptr;
            if (albums::isObjectId(left) && leftIn)
                refreshPreview(leftIn, left, true);
        }
        updateCursor(browser, false, QPoint(-1, -1));
        break;
    }

    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        QTextBrowser* browser = browserForViewport(watched);
        if (!browser)
            break;
        auto*     me  = static_cast<QMouseEvent*>(event);
        const Hit hit = previewAt(browser, me->pos());
        if (hit.key.isEmpty()) {
            if (albums::isObjectId(hit.object) && me->button() == Qt::LeftButton)
                return true; // 2.2 album: a gap or an item still on its way; no text selection from there
            break;
        }
        if (me->button() == Qt::RightButton)
            return true; // the context menu event follows
        if (me->button() != Qt::LeftButton)
            break;
        const MediaEntry* e = m_core->entry(hit.key);
        // 2.2 spoiler: a covered video is pressed like a picture (no controls), and the second click of
        // a double click that revealed a spoiler doesn't play or open it as well.
        const bool hidden = m_core->isSpoilerHidden(hit.key);
        const bool video  = e && e->kind == MediaKind::Video && !hidden && hit.tile < 0; // 2.2 album: a tile is no player
        const bool audio  = e && !hidden && hit.tile < 0 && m_media && m_media->mode(hit.key) == InlineMediaController::Mode::Audio; // 2.2 audio
        if (event->type() == QEvent::MouseButtonDblClick && m_reveals && m_reveals->revealedWithin(hit.key, QApplication::doubleClickInterval()))
            return true;
        if (event->type() == QEvent::MouseButtonDblClick && !video && !audio)
            return true; // the first click already opened it
        m_pressedObject        = hit.object; // 2.2 album
        m_pressedTile          = hit.tile;
        m_pressedKey           = hit.key;
        m_pressBrowser         = browser;
        m_pressRect            = hit.rect;
        m_pressDuSize          = hit.duSize; // 2.5 zoom
        m_pressScale           = hit.scale;
        m_pressPos             = me->pos(); // 2.2 drag-out
        m_lastBrowser          = browser;
        m_pressControlsVisible = audio || (video && m_media && m_media->overlay(hit.key).controlsVisible);
        if (audio) { // 2.2 audio: the card's seek bar is always there; a press on it seeks (and drags)
            const QSize           size  = hit.duSize; // 2.5 zoom: du
            const QPointF         local = hit.duAt(me->localPos());
            const PlaybackOverlay o     = m_media->overlay(hit.key);
            const PreviewStyle    style = styleFor(browser);
            if (audioZoneAt(*e, o, style, size, local) == VideoZone::Seek) {
                m_seeking    = true;
                m_lastSeekMs = QDateTime::currentMSecsSinceEpoch();
                m_media->click(hit.key, VideoZone::Seek, audioSeekFractionAt(*e, o, style, size, local));
            }
        } else if (video && m_media) {
            const QSize   size  = hit.duSize; // 2.5 zoom: du
            const QPointF local = hit.duAt(me->localPos());
            if (videoZoneAt(size, local, !m_media->overlay(hit.key).playing) == VideoZone::Seek && m_pressControlsVisible) {
                m_seeking    = true;
                m_lastSeekMs = QDateTime::currentMSecsSinceEpoch();
                m_media->click(hit.key, VideoZone::Seek, seekFractionAt(size, local));
            }
        }
        if (albums::isObjectId(hit.object))
            refreshPreview(browser, hit.object, true); // 2.2 album: the pressed tile
        else
            repaintPointerState(browser, hit.key, true); // the press shows before the release acts
        return true;
    }

    case QEvent::MouseButtonRelease: {
        QTextBrowser* browser = browserForViewport(watched);
        if (!browser)
            break;
        auto* me = static_cast<QMouseEvent*>(event);
        if (me->button() == Qt::RightButton) {
            if (!previewAt(browser, me->pos()).key.isEmpty())
                return true;
            break;
        }
        if (me->button() != Qt::LeftButton || m_pressedKey.isEmpty())
            break;
        const QString pressed       = m_pressedKey;
        const QString pressedObject = m_pressedObject; // 2.2 album
        const int     pressedTile   = m_pressedTile;
        m_pressedKey.clear();
        m_pressedObject.clear();
        m_pressedTile = -1;
        if (m_seeking) {
            m_seeking = false;
            if (m_media)
                m_media->click(pressed, VideoZone::Seek, seekFraction(browser, pressed, m_pressDuSize, m_pressScale.toDu(me->localPos() - m_pressRect.topLeft())));
            return true;
        }
        if (m_pressBrowser == browser) {
            if (albums::isObjectId(pressedObject))
                refreshPreview(browser, pressedObject, true); // 2.2 album
            else
                repaintPointerState(browser, pressed, true);
        }
        const Hit hit = previewAt(browser, me->pos());
        if (hit.key == pressed && hit.object == pressedObject && hit.tile == pressedTile && m_pressBrowser == browser) // 2.2 album: the same tile
            activate(hit, me->localPos(), m_pressControlsVisible);
        return true;
    }

    case QEvent::ContextMenu: {
        QTextBrowser* browser = browserForViewport(watched);
        if (!browser)
            break;
        auto*     ce  = static_cast<QContextMenuEvent*>(event);
        const Hit hit = previewAt(browser, ce->pos());
        if (hit.key.isEmpty())
            break;
        m_lastBrowser = browser;
        showContextMenu(browser, hit.key, ce->globalPos(), hit.tile >= 0 ? hit.object : QString()); // 2.2 album
        return true;
    }

    case QEvent::ToolTip: {
        QTextBrowser* browser = browserForViewport(watched);
        if (!browser)
            break;
        auto*     he  = static_cast<QHelpEvent*>(event);
        const Hit hit = previewAt(browser, he->pos());
        if (hit.key.isEmpty() && hit.tile < 0) { // 2.2 album: an item still on its way has a tip, a gap none
            if (!albums::isObjectId(hit.object))
                break;
            QToolTip::hideText();
            return true;
        }
        QRect         area;
        const QString text = toolTipText(browser, hit, QPointF(he->pos()), &area);
        if (text.isEmpty())
            QToolTip::hideText();
        else
            QToolTip::showText(he->globalPos(), text, browser->viewport(), area);
        return true;
    }

    // 2.5 zoom: the scale's cached inputs (TeamSpeak may set the document font directly, without a widget event):
    // cheap comparisons, a pass only when one of them changed.
    case QEvent::Paint:
        if (QTextBrowser* browser = browserForViewport(watched))
            checkScale(browser, false);
        break;

    // 2.7.1 dark mode: a chat hidden when TeamSpeak's look changed and not drawn for it since (the relayout timer draws a
    // hidden chat too, when it gets an event): its pictures for the new look before its first paint (Qt has given it its
    // size by now; dark mode puts its place back at the chat's own Show, which comes after this one). Pictures a redraw
    // for the look kept while the chat was hidden: those near the view now.
    case QEvent::Show:
        if (QTextBrowser* browser = browserForViewport(watched)) {
            if (View* v = viewFor(browser); v && v->lookPending) {
                v->lookPending = false;
                redrawForLook(browser, true, "at show");
            } else if (v && !v->lookOld.isEmpty()) {
                drawOldLooks(browser, *v, true, "at show");
            }
            // 2.7.2 (D3): the scroll range for the document as it is now. Qt laid the hidden chat out again for its size and
            // for what changed while it was hidden (a new look), and reports a layout it finished outside an edit on a 0 ms
            // timer: the first paint showed the old range (the scroll bar's handle changed size right after). Nothing
            // moves (the value stays); a chat laid out already costs nothing. (The places the chat's own Show puts back
            // sync it again.)
            chatscroll::syncRange(browser);
#ifdef TSMEDIA_TESTHOOKS // 2.7.1: the live test's first Show of each chat
            if (View* v = viewFor(browser); v && !v->testShown) {
                v->testShown    = true;
                QScrollBar* bar = browser->verticalScrollBar();
                ts3::log(QString::fromLatin1("[test] place: chat %1 first shown: scroll %2/%3 (end %4), viewport %5x%6, blocks %7, hold %8, cursor %9")
                             .arg(v->number)
                             .arg(bar->value())
                             .arg(bar->maximum())
                             .arg(isAtBottom(browser) ? 1 : 0)
                             .arg(browser->viewport()->width())
                             .arg(browser->viewport()->height())
                             .arg(browser->document()->blockCount())
                             .arg(v->hold ? (v->hold->active() ? QString::fromLatin1("active") : QString::fromLatin1("ended")) : QString::fromLatin1("none"))
                             .arg(browser->textCursor().position()));
            }
#endif
        }
        break;

    // A new chat width re-lays the previews out; a theme switch (palette / style sheet) re-renders
    // them in the new colours.
    case QEvent::Resize:
    case QEvent::PaletteChange:
    case QEvent::StyleChange:
        if (QTextBrowser* browser = browserForViewport(watched))
            scheduleRelayout(browser);
        break;

    case QEvent::DragEnter:
    case QEvent::DragMove: {
        auto* de = static_cast<QDragMoveEvent*>(event);
        if (filedrag::isOwn(de->mimeData())) {
            // 2.2 drag-out: a file dragged out of a chat is not dropped back (not even as a path in the
            // input): the no-drop cursor shows, whatever the settings and modifier keys.
            hideDropOverlay();
            de->setDropAction(Qt::IgnoreAction);
            de->ignore();
            return true;
        }
        if (!s.interceptDragDrop || (de->keyboardModifiers() & Qt::ShiftModifier) || !acceptsDrop(de->mimeData())) {
            hideDropOverlay(); // Shift: TeamSpeak's own drop
            break;
        }
        // Where it would go is checked when the drag enters a widget (or Shift is let go), not on every move.
        // 2.2 compose: what the drop does follows Ctrl live.
        if (event->type() == QEvent::DragEnter || !m_dropOverlay || !m_dropOverlay->isVisible() || dropSendsNow(de) != m_dropNow) {
            if (event->type() == QEvent::DragEnter || !m_dropOverlay || !m_dropOverlay->isVisible())
                m_dropBlock = checkSend(qobject_cast<QWidget*>(watched), &m_dropTarget);
            m_dropNow = dropSendsNow(de);
            showDropOverlay(qobject_cast<QWidget*>(watched), de->mimeData());
        }
        // Kept as the drag target either way; "no drop" when nothing could be sent from here.
        de->setDropAction(m_dropBlock == SendBlock::None ? Qt::CopyAction : Qt::IgnoreAction);
        de->accept();
        return true;
    }

    case QEvent::DragLeave:
        hideDropOverlay();
        break;

    case QEvent::Drop: {
        hideDropOverlay();
        auto* de = static_cast<QDropEvent*>(event);
        if (filedrag::isOwn(de->mimeData())) { // 2.2 drag-out
            de->setDropAction(Qt::IgnoreAction);
            de->ignore();
            return true;
        }
        if (!s.interceptDragDrop || (de->keyboardModifiers() & Qt::ShiftModifier) || !acceptsDrop(de->mimeData()))
            break;
        auto*           widget = qobject_cast<QWidget*>(watched);
        ChatTarget      target;
        const SendBlock block = checkSend(widget, &target);
        if (block != SendBlock::None) {
            warnCantSend(widget, block);
            de->setDropAction(Qt::IgnoreAction);
            de->accept();
            return true;
        }
        // 2.2 compose: the send window, unless the drop sends right away (the setting, or Ctrl). A drop
        // where nothing could be sent opens the window anyway, so it says why before anything fails.
        const QMimeData* mime = de->mimeData();
        bool             now  = dropSendsNow(de);
        if (now && mime->hasUrls()) {
            const qint64 limit = static_cast<qint64>(Settings::instance().forServer(ts3::serverUid(target.sch)).uploadMaxMB) * 1024 * 1024; // 2.2 per-server settings
            bool         any   = false;
            for (const QUrl& url : mime->urls()) {
                const QFileInfo fi(url.toLocalFile());
                any = any || compose::checkFile(fi.exists(), fi.isFile(), fi.size(), limit) == compose::Problem::None;
            }
            now = any;
        }
        if (now) {
            sendMime(mime, target);
        } else {
            QStringList paths;
            for (const QUrl& url : mime->urls())
                paths.append(url.toLocalFile());
            // Copied now: the drag's data is gone once this event returns. Opened after it returns, so the
            // drag source isn't kept waiting.
            const QImage            image = paths.isEmpty() ? qvariant_cast<QImage>(mime->imageData()) : QImage();
            const QPointer<QWidget> source(widget);
            QMetaObject::invokeMethod(this, [this, source, paths, image, target] { openCompose(source.data(), paths, image, target); }, Qt::QueuedConnection);
        }
        de->setDropAction(Qt::CopyAction);
        de->accept();
        return true;
    }

    case QEvent::KeyPress: {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (!s.interceptPaste || !ke->matches(QKeySequence::Paste))
            break;
        const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
        if (!mime)
            break;
        const bool files = mime->hasUrls() && acceptsDrop(mime);
        const bool image = !mime->hasUrls() && mime->hasImage() && (!mime->hasText() || mime->text().trimmed().isEmpty());
        if (!files && !image)
            break;
        if (ke->isAutoRepeat())
            return true; // a held Ctrl+V asks once
        auto*           widget = qobject_cast<QWidget*>(watched);
        ChatTarget      target;
        const SendBlock block = checkSend(widget, &target);
        if (block != SendBlock::None) {
            warnCantSend(widget, block); // no prompt for something that would fail anyway
            return true;
        }
        // What is on the clipboard may be old and unseen: nothing is sent before the user saw it.
        // The data is copied now, the clipboard can change while the send window is open.
        QStringList paths;
        if (files) {
            for (const QUrl& url : mime->urls())
                paths.append(url.toLocalFile());
        }
        // 2.2 compose: text already typed in the chat input becomes the caption (one line, up to the
        // caption's length); the input is cleared only after a send, and only if it still holds that text.
        QTextEdit* input = qobject_cast<QTextEdit*>(widget);
        if (!input && widget)
            input = qobject_cast<QTextEdit*>(widget->parentWidget()); // the input's viewport
        const QString typed   = typedText(input); // 2.2.1: never TeamSpeak's placeholder
        const QString trimmed = typed.trimmed();
        const bool    oneLine = !trimmed.contains(QLatin1Char('\n')) && !trimmed.contains(QChar::LineSeparator) && !trimmed.contains(QChar::ParagraphSeparator);
        const bool    prefill = !trimmed.isEmpty() && oneLine && trimmed.size() <= kCaptionMaxChars;
        openCompose(widget, paths, files ? QImage() : qvariant_cast<QImage>(mime->imageData()), target, prefill ? trimmed : QString(),
                    prefill ? input : nullptr, typed);
        return true;
    }

    default:
        break;
    }
    return QObject::eventFilter(watched, event);
}

// ============================================================================================
// Chat targets
// ============================================================================================

QTabBar* ChatIntegration::chatTabBarFor(QWidget* widget) const
{
    for (QWidget* anc = widget; anc; anc = anc->parentWidget()) {
        QTabBar* fallback = nullptr;
        for (QTabBar* bar : anc->findChildren<QTabBar*>()) {
            if (!bar->isVisible())
                continue;
            if (bar->inherits("ChatTabBar"))
                return bar;
            if (!fallback && bar->parentWidget() && bar->parentWidget()->inherits("ChatTabWidget"))
                fallback = bar;
        }
        if (fallback)
            return fallback;
    }
    return nullptr;
}

// The chat tab is identified by its place, not by guessing from names (a private chat with "Alex"
// must not be mistaken for the channel "Alex's Room"): TeamSpeak's chat tabs are the server tab,
// the channel tab, then private chats; the first two cannot be closed or moved. A private chat
// whose partner cannot be identified (left the server, renamed, ...) is refused: what was meant
// for one person must never end up in the channel or server chat instead.
bool ChatIntegration::resolveTarget(QWidget* widget, ChatTarget* target) const
{
    ChatTarget t;
    t.sch   = ts3::currentConnection();
    t.mode  = TextMessageTarget_CHANNEL;
    *target = t;

    QTabBar*  bar   = widget ? chatTabBarFor(widget) : nullptr;
    const int index = bar ? bar->currentIndex() : -1;
    if (index < 0 || !ts3::isConnected(t.sch))
        return true; // no chat tabs to tell apart (Core reports a missing connection itself)
    target->serverUid = ts3::serverUid(t.sch); // a retry checks it is still the same server

    if (index == 0) {
        target->mode = TextMessageTarget_SERVER;
        return true;
    }
    const TabText tab = cleanTabText(bar->tabText(index));
    if (index == 1 && tabShows(tab, ts3::channelName(t.sch, ts3::ownChannel(t.sch))))
        return true;
    if (const anyID client = clientForTab(t.sch, tab)) {
        target->mode      = TextMessageTarget_CLIENT;
        target->clientId  = client;
        target->clientUid = ts3::clientUid(t.sch, client); // client ids are reused: the message follows the person
        return true;
    }
    return index == 1; // the channel tab (its text may lag behind a channel rename)
}

bool ChatIntegration::resolveCurrentTarget(ChatTarget* target, QWidget** source) const
{
    QWidget* widget = nullptr;
    for (const auto& input : m_inputs) {
        if (input && input->isVisible()) {
            widget = input;
            break;
        }
    }
    if (!widget)
        widget = visibleChatBrowser();
    if (source)
        *source = widget;
    return resolveTarget(widget, target);
}

// Checked before the file picker, the paste prompt and a drop, so the user never picks files that
// can only fail afterwards.
ChatIntegration::SendBlock ChatIntegration::checkSend(QWidget* widget, ChatTarget* target) const
{
    if (!resolveTarget(widget, target))
        return SendBlock::NoRecipient;
    if (!ts3::isConnected(target->sch))
        return SendBlock::NotConnected;
    // Files always go to the own channel's file browser, whichever chat announces them.
    if (ts3::channelHasPassword(target->sch, ts3::ownChannel(target->sch)))
        return SendBlock::Password;
    return SendBlock::None;
}

QString ChatIntegration::blockText(SendBlock block) const
{
    switch (block) {
    case SendBlock::NoRecipient:
        return noRecipientText(); // Core's wording (a retry says the same)
    case SendBlock::NotConnected:
        return notConnectedText(); // Core's wording
    case SendBlock::Password:
        return uploadErrorText(MediaError::Password);
    case SendBlock::None:
        break;
    }
    return {};
}

// What happened, at the place the user acted (a tooltip) and in the chat, where it stays readable.
void ChatIntegration::warnCantSend(QWidget* widget, SendBlock block) const
{
    const QString text = blockText(block);
    if (text.isEmpty())
        return;
    if (QTextBrowser* chat = chatBrowserFor(widget))
        updateLineColors(chat); // 2.7 F6
    ts3::printWarning(ts3::currentConnection(), text);
    if (widget && widget->isVisible())
        QToolTip::showText(widget->mapToGlobal(QPoint(12, widget->height() / 2)), text, widget);
}

QTextBrowser* ChatIntegration::chatBrowserFor(QWidget* widget) const
{
    if (QTextBrowser* browser = browserForViewport(widget))
        return browser;
    // The chat input: the chat shown above it (their nearest common ancestor holds both).
    for (QWidget* anc = widget ? widget->parentWidget() : nullptr; anc; anc = anc->parentWidget()) {
        for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it) {
            QTextBrowser* b = it->browser;
            if (b && b->isVisible() && anc->isAncestorOf(b))
                return b;
        }
    }
    return visibleChatBrowser();
}

// 2.2 compose: Settings::dropOpensSendWindow, the other way round while Ctrl is held.
bool ChatIntegration::dropSendsNow(const QDropEvent* drop) const
{
    const bool ctrl = drop && (drop->keyboardModifiers() & Qt::ControlModifier);
    return Settings::instance().dropOpensSendWindow == ctrl;
}

// Uses m_dropBlock / m_dropTarget, checked when the drag entered widget, and m_dropNow.
void ChatIntegration::showDropOverlay(QWidget* widget, const QMimeData* mime)
{
    QTextBrowser* browser = chatBrowserFor(widget);
    if (!browser || !mime) {
        hideDropOverlay();
        return;
    }
    auto* overlay = static_cast<DropOverlay*>(m_dropOverlay.data());
    if (!overlay) {
        overlay       = new DropOverlay(browser);
        m_dropOverlay = overlay;
    } else if (overlay->parentWidget() != browser) {
        overlay->setParent(browser);
    }
    const PreviewStyle style = styleFor(browser);
    overlay->setFont(style.font);
    overlay->setGeometry(browser->viewport()->geometry());

    QString title;
    QString subtitle;
    QString hint = i18n::t("Hold Shift to drop without sending");
    if (m_dropBlock == SendBlock::None) {
        // 2.2 compose: "now" when the drop sends right away; the hint says what Ctrl does instead.
        const int count = mime->hasUrls() ? mime->urls().size() : 0;
        if (count == 1) {
            // "Drop to send “holiday.jpg”": the name is shortened in the middle, the quotes stay.
            const QString      prefix = m_dropNow ? i18n::t("Drop to send “%1” now") : i18n::t("Drop to send “%1”");
            const QFontMetrics fm(overlay->titleFont());
            const int          room   = qMax(40, static_cast<int>(overlay->textWidth()) - fm.horizontalAdvance(prefix.arg(QString())));
            title = prefix.arg(fm.elidedText(displayFileName(QFileInfo(mime->urls().first().toLocalFile()).fileName()), Qt::ElideMiddle, room));
        } else if (count > 1) {
            title = (m_dropNow ? i18n::t("Drop to send %1 files now") : i18n::t("Drop to send %1 files")).arg(count);
        } else {
            title = m_dropNow ? i18n::t("Drop to send the image now") : i18n::t("Drop to send the image");
        }
        subtitle                = i18n::t("to %1").arg(describeTarget(m_dropTarget));
        const bool    window    = Settings::instance().dropOpensSendWindow;
        const QString shiftHint = i18n::t("Shift: TeamSpeak's own drop");
        if (!m_dropNow)
            hint = i18n::t("Opens the send window") + dot() + (window ? i18n::t("Ctrl: send right away") : i18n::t("Release Ctrl to send right away")) + dot() + shiftHint;
        else
            hint = (window ? i18n::t("Release Ctrl to open the send window") : i18n::t("Hold Ctrl to open the send window first")) + dot() + shiftHint;
    } else {
        title    = i18n::t("Can't send files here");
        subtitle = m_dropBlock == SendBlock::NoRecipient ? i18n::t("Can't tell who this private chat is with (they may have left the server).")
                                                         : blockText(m_dropBlock);
    }
    overlay->setContent(style.dark, m_dropBlock != SendBlock::None, title, subtitle, hint);
    overlay->show();
    overlay->raise();
}

void ChatIntegration::hideDropOverlay()
{
    if (m_dropOverlay && m_dropOverlay->isVisible())
        m_dropOverlay->hide();
}

QString ChatIntegration::describeTarget(const ChatTarget& target) const
{
    switch (target.mode) {
    case TextMessageTarget_SERVER: {
        const QString name = ts3::serverName(target.sch);
        return name.isEmpty() ? i18n::t("everyone on the server")
                              : i18n::t("everyone on the server “%1”").arg(name);
    }
    case TextMessageTarget_CLIENT: {
        const QString name = nicknameOf(target.sch, target.clientId);
        return name.isEmpty() ? i18n::t("this private chat") : i18n::t("%1 (private chat)").arg(name);
    }
    default: {
        const QString name = ts3::isConnected(target.sch) ? ts3::channelName(target.sch, ts3::ownChannel(target.sch)) : QString();
        return name.isEmpty() ? i18n::t("the channel") : i18n::t("the channel “%1”").arg(name);
    }
    }
}

namespace {

// 2.2 compose: a client's unique identity, empty when no such client is on the server.
QString uniqueIdOf(uint64 sch, anyID client)
{
    char* uid = nullptr;
    if (!client || !ts3::funcs.getClientVariableAsString || ts3::funcs.getClientVariableAsString(sch, client, CLIENT_UNIQUE_IDENTIFIER, &uid) != ERROR_ok)
        return {};
    return ts3::takeString(uid);
}

bool sameTarget(const ChatTarget& a, const ChatTarget& b)
{
    return a.sch == b.sch && a.mode == b.mode && a.clientId == b.clientId;
}

} // namespace

// 2.2 compose: the send window replaces 2.1's paste prompt. Non-blocking (no nested event loop inside
// the event filter), owned by us and named "tsmedia..." so neither ChatIntegration's destructor nor
// plugin shutdown can leave it behind.
void ChatIntegration::openCompose(QWidget* source, const QStringList& files, const QImage& image, const ChatTarget& target,
                                  const QString& caption, QTextEdit* input, const QString& inputText)
{
    if (files.isEmpty() && image.isNull())
        return;
    if (m_compose) {
        // It is window-modal: only a hotkey or the menu get here. The same chat gets the new items.
        if (sameTarget(m_compose->target(), target)) {
            m_compose->addFiles(files);
            m_compose->addImage(image);
        }
        m_compose->raise();
        m_compose->activateWindow();
        return;
    }

    // A private chat is with this person for as long as the window is open (ids are reused).
    const bool                      privateChat = target.mode == TextMessageTarget_CLIENT;
    const QString                   partnerUid  = privateChat ? uniqueIdOf(target.sch, target.clientId) : QString();
    const QString                   partnerName = privateChat ? nicknameOf(target.sch, target.clientId) : QString();
    const QPointer<ChatIntegration> self(this);

    ComposeHost host;
    host.describeTarget = [self](const ChatTarget& t) { return self ? self->describeTarget(t) : QString(); };
    host.blocker        = [partnerUid, partnerName](const ChatTarget& t) -> QString {
        if (!ts3::isConnected(t.sch))
            return notConnectedText();
        if (t.mode == TextMessageTarget_CLIENT) {
            if (!t.clientId || partnerUid.isEmpty())
                return i18n::t("Can't tell who this private chat is with (they may have left the server).");
            if (uniqueIdOf(t.sch, t.clientId) != partnerUid)
                return i18n::t("%1 left the server, so nothing can be sent to this private chat.").arg(partnerName);
        }
        // Files always go to the own channel's file browser, whichever chat announces them.
        if (ts3::channelHasPassword(t.sch, ts3::ownChannel(t.sch)))
            return uploadErrorText(MediaError::Password);
        return {};
    };
    // 2.2 per-server settings: the upload size limit, folder and note of the server the chat is on.
    host.uploadLimitMB = [](const ChatTarget& t) { return Settings::instance().forServer(ts3::serverUid(t.sch)).uploadMaxMB; };
    host.linkContext   = [](const ChatTarget& t) {
        const Settings       s = Settings::instance().forServer(ts3::serverUid(t.sch));
        compose::LinkContext context;
        QString              address;
        quint16              port = 0;
        if (ts3::getServerAddress(t.sch, &address, &port)) {
            context.host = address;
            context.port = port;
        }
        const QString uid = ts3::serverUid(t.sch);
        if (!uid.isEmpty())
            context.serverUid = uid;
        context.channelId   = ts3::ownChannel(t.sch);
        context.remoteDir   = Settings::normalizeUploadDirectory(s.uploadDirectory);
        context.previews    = s.generatePreviews;
        context.notice      = s.addRequiredNotice;
        context.downloadUrl = s.pluginDownloadUrl;
        return context;
    };
    host.savePastedImage = [](const QImage& picture) {
        return compose::savePastedImage(picture, ts3::dataDir() + QStringLiteral("/paste"), Settings::instance().convertLargePngToJpeg);
    };
    // 2.2 reply: while a reply to this chat is being written, the files go out as it (its quote line
    // before the caption); the window shows "Replying to …" (its x sends them without the reply).
    host.send = [self](const SendRequest& request) {
        if (!self || !self->m_core)
            return 0;
        SendRequest reply = request;
        if (self->m_replies)
            reply.replyLead = self->m_replies->leadFor(request.target);
        const int batch = self->m_core->send(reply);
        if (batch != 0 && self->m_replies && !reply.replyLead.isEmpty())
            self->m_replies->sentWithFiles(request.target);
        return batch;
    };
    host.replyLine = [self](QWidget* parent, const ChatTarget& t) { return self && self->m_replies ? self->m_replies->composeLine(parent, t) : nullptr; };
    host.rememberAlbum = [](bool album) {
        Settings& s = Settings::instance();
        if (s.sendAsAlbum != album) {
            s.sendAsAlbum = album;
            s.save();
        }
    };
    host.albumDefault = Settings::instance().sendAsAlbum;
    // 2.4 compress: the Quality combo; 2.2 per-server: with the upload limit of the server the chat is on.
    host.compressOptions = [sch = target.sch] { return Core::compressOptions(SendQuality::Auto, ts3::serverUid(sch)); };
    // 2.2 editor: edited copies under <dataDir>/edit (Core clears it at start-up), the paste rule, and
    // the editor's last choices.
    {
        const Settings& s           = Settings::instance();
        host.editDirectory          = ts3::dataDir() + QStringLiteral("/edit");
        host.convertLargePngToJpeg  = s.convertLargePngToJpeg;
        host.editorPrefs.color      = s.editorColor;
        host.editorPrefs.stroke     = s.editorStroke;
        host.editorPrefs.hideMode   = s.editorHideMode;
        host.rememberEditorPrefs    = [](const imageedit::Prefs& prefs) {
            Settings& settings = Settings::instance();
            if (settings.editorColor == prefs.color && settings.editorStroke == prefs.stroke && settings.editorHideMode == prefs.hideMode)
                return;
            settings.editorColor    = prefs.color;
            settings.editorStroke   = prefs.stroke;
            settings.editorHideMode = prefs.hideMode;
            settings.save();
        };
    }

    QWidget* parent = mainWindow();
    if (!parent && source)
        parent = source->window();
    auto* dialog = new ComposeDialog(std::move(host), target, parent);
    dialog->addFiles(files);
    dialog->addImage(image);
    if (!caption.isEmpty())
        dialog->setPrefilledCaption(caption);
    // The chat input's text went out as the caption: it is cleared once the caption is in the chat
    // (onCaptionSettled), unless it changed meanwhile or the caption was emptied in the window (the text
    // then stays for a message of its own). If the caption never gets posted, the text stays.
    const QPointer<QObject> chatInput(input);
    connect(dialog, &ComposeDialog::sent, this, [this, chatInput, inputText, caption](const QString& sentCaption, int batch) {
        if (chatInput && batch != 0 && !caption.isEmpty() && !sentCaption.isEmpty())
            m_captionClears.insert(batch, {chatInput, inputText});
    });
    m_compose = dialog;
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

// ---- 2.2 voice -------------------------------------------------------------------------------------

bool ChatIntegration::voiceTarget(ChatTarget* target, QString* description, QWidget** anchor)
{
    QWidget* source = nullptr;
    resolveCurrentTarget(target, &source);
    const SendBlock block = checkSend(source, target);
    if (block == SendBlock::Password) {
        // The file goes to the own channel's file browser, which a password channel doesn't allow.
        const QString text = i18n::t("Voice messages can't be sent from password-protected channels. Join another channel, then try again.");
        if (QTextBrowser* chat = chatBrowserFor(source))
            updateLineColors(chat); // 2.7 F6
        ts3::printWarning(ts3::currentConnection(), text);
        if (source && source->isVisible())
            QToolTip::showText(source->mapToGlobal(QPoint(12, source->height() / 2)), text, source);
        return false;
    }
    if (block != SendBlock::None) {
        warnCantSend(source, block);
        return false;
    }
    *description = describeTarget(*target);
    QWidget* input = nullptr; // the recorder sits right above the chat input
    for (const auto& w : m_inputs) {
        if (w && w->isVisible()) {
            input = w;
            break;
        }
    }
    *anchor = input ? input : source;
    return true;
}

void ChatIntegration::pauseAllPlayback()
{
    if (m_media)
        m_media->pauseAll();
    if (m_viewer)
        m_viewer->pausePlayback();
}

// 2.2.1 mic: the mic button's state; the same checks as voiceTarget(), without saying anything.
QString ChatIntegration::voiceBlockReason() const
{
    ChatTarget target;
    QWidget*   source = nullptr;
    resolveCurrentTarget(&target, &source);
    switch (checkSend(source, &target)) {
    case SendBlock::None:
        break;
    case SendBlock::NotConnected:
        return i18n::t("Connect to a server to send voice messages.");
    case SendBlock::Password:
        return i18n::t("Voice messages can't be sent from password-protected channels. Join another channel.");
    case SendBlock::NoRecipient:
        return i18n::t("Can't tell who this private chat is with (they may have left the server).");
    }
    return {};
}

namespace {

// 2.2.1: what the recorder needs from the chat. The controller is deleted first in ~ChatIntegration, so
// chat and core outlive every call.
VoiceController::Host voiceHostFor(ChatIntegration* chat, Core* core)
{
    VoiceController::Host host;
    host.target           = [chat](ChatTarget* t, QString* description, QWidget** anchor) { return chat->voiceTarget(t, description, anchor); };
    host.blockReason      = [chat] { return chat->voiceBlockReason(); };
    host.describe         = [chat](const ChatTarget& t) { return chat->voiceTargetText(t); };
    host.pauseAllPlayback = [chat] { chat->pauseAllPlayback(); };
    host.send             = [core](const SendRequest& request) { core->send(request); };
    host.microphone       = &VoiceController::teamSpeakMicrophone; // TeamSpeak's own capture device
    host.pointerHeld      = &VoiceController::primaryButtonHeld;   // hold to record: a release TeamSpeak never saw
    host.visibleTarget    = [chat] { return chat->currentTarget(); }; // ... and another chat tab come up meanwhile
    return host;
}

} // namespace

// ---- end 2.2 voice ---------------------------------------------------------------------------------

ChatTarget ChatIntegration::currentTarget() const
{
    ChatTarget target;
    if (!resolveCurrentTarget(&target, nullptr)) {
        // A private chat whose partner is unknown: a target nothing is delivered to, never the channel.
        target.mode     = TextMessageTarget_CLIENT;
        target.clientId = 0;
    }
    return target;
}

QTextBrowser* ChatIntegration::visibleChatBrowser() const
{
    QTextBrowser* fallback = nullptr;
    for (auto it = m_views.constBegin(); it != m_views.constEnd(); ++it) {
        QTextBrowser* b = it->browser;
        if (!b || !b->isVisible())
            continue;
        if (b->window()->isActiveWindow())
            return b;
        if (!fallback)
            fallback = b;
    }
    return fallback;
}

void ChatIntegration::pickAndSendFiles()
{
    static QString lastDir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    ChatTarget     target;
    QWidget*       source = nullptr;
    resolveCurrentTarget(&target, &source); // finds the chat input (or chat) the command came from
    // 2.2 compose: while the send window is open (window-modal: the hotkey or the menu), it is raised,
    // and for the same chat its own picker adds the files.
    if (m_compose) {
        m_compose->raise();
        m_compose->activateWindow();
        if (sameTarget(m_compose->target(), target))
            m_compose->addFromPicker();
        return;
    }
    // Checked before the picker opens: choosing files that can only fail afterwards wastes the effort.
    const SendBlock block = checkSend(source, &target);
    if (block != SendBlock::None) {
        warnCantSend(source, block);
        return;
    }
    // The title names the destination, like the send window: "Send files to the channel “Lobby”".
    const QPointer<ChatIntegration> guard(this); // the picker runs its own event loop
    const QPointer<QWidget>         from(source);
    const QStringList               files = QFileDialog::getOpenFileNames(
        mainWindow(), i18n::t("Send files to %1").arg(describeTarget(target)), lastDir,
        i18n::t("All files (*.*);;Images (*.png *.jpg *.jpeg *.jfif *.gif *.webp *.bmp);;Videos (*.mp4 *.webm *.mkv *.mov *.avi *.wmv *.m4v *.3gp *.mts *.m2ts *.mpg)"));
    if (!guard || files.isEmpty())
        return;
    lastDir = QFileInfo(files.first()).absolutePath();
    openCompose(from.data(), files, QImage(), target); // 2.2 compose: caption, spoilers, what can't be sent
}

// 2.3 attach: "Photo or video" and "Document" in the paperclip's menu. Like pickAndSendFiles, for the chat
// of the input the paperclip is in; the chosen files go into the send window.
void ChatIntegration::pickFiles(QWidget* source, bool media)
{
    static QString lastMediaDir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    static QString lastFileDir  = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    ChatTarget     target;
    QWidget*       from = source;
    if (!from || !resolveTarget(from, &target))
        resolveCurrentTarget(&target, &from);
    if (m_compose) {
        m_compose->raise();
        m_compose->activateWindow();
        if (sameTarget(m_compose->target(), target))
            m_compose->addFromPicker();
        return;
    }
    const SendBlock block = checkSend(from, &target);
    if (block != SendBlock::None) {
        warnCantSend(from, block);
        return;
    }
    QString& lastDir = media ? lastMediaDir : lastFileDir;
    const QString filter =
        media ? i18n::t("Photos and videos (*.png *.jpg *.jpeg *.jfif *.gif *.webp *.bmp *.mp4 *.webm *.mkv *.mov *.avi *.wmv *.m4v *.3gp *.mts *.m2ts *.mpg);;"
                        "Photos (*.png *.jpg *.jpeg *.jfif *.gif *.webp *.bmp);;Videos (*.mp4 *.webm *.mkv *.mov *.avi *.wmv *.m4v *.3gp *.mts *.m2ts *.mpg);;"
                        "All files (*.*)")
              : i18n::t("All files (*.*)");
    const QPointer<ChatIntegration> guard(this); // the chooser runs its own event loop
    const QPointer<QWidget>         origin(from);
    const QStringList files = QFileDialog::getOpenFileNames(mainWindow(), (media ? i18n::t("Send photos or videos to %1") : i18n::t("Send files to %1")).arg(describeTarget(target)),
                                                            lastDir, filter);
    if (!guard || files.isEmpty())
        return;
    lastDir = QFileInfo(files.first()).absolutePath();
    openCompose(origin.data(), files, QImage(), target); // caption, spoilers, what can't be sent
}

// 2.2 compose: the caption that came from the chat input is in the chat now (or never will be).
void ChatIntegration::onCaptionSettled(int batch, bool posted)
{
    const CaptionClear clear = m_captionClears.take(batch);
    auto*              input = qobject_cast<QTextEdit*>(clear.input.data());
    if (posted && input && typedText(input) == clear.text) // the send window has the focus: read past a placeholder
        input->clear();
}

QString ChatIntegration::typedText(QTextEdit* input) const
{
    if (!input)
        return {};
    ChatInputs* inputs = m_emoji ? m_emoji->inputs() : nullptr;
    return inputs ? inputs->typedText(input) : input->toPlainText();
}

void ChatIntegration::onUploadChanged(int id)
{
    // 2.4 link previews: a link preview's files go up quietly (no toast). Gone jobs still reach the toast,
    // which only forgets rows it has.
    if (const UploadJob* job = m_core->upload(id); job && job->background)
        return;
    QTextBrowser* host = visibleChatBrowser();
    if (!host)
        return;
    if (!m_toast)
        m_toast = new UploadToast(m_core, host);
    else if (m_toast->parentWidget() != host)
        m_toast->setHost(host);
    const bool dark = styleFor(host).dark; // TeamSpeak's light or dark theme, like the previews
    m_toast->setDark(dark);
    updateLineColors(host); // 2.7 F6
    m_toast->updateJob(id);
}

// ============================================================================================
// Diagnostics
// ============================================================================================

// Test builds only (-DTSMEDIA_TESTHOOKS=ON): numbered snapshots of a chat after previews were
// inserted / refreshed / animated; at most one per 1.5 s per chat, the last 30 are kept.
void ChatIntegration::requestSnapshot(QTextBrowser* browser, const QString& reason)
{
#ifdef TSMEDIA_TESTHOOKS
    View* view = viewFor(browser);
    if (!view)
        return;
    view->snapshotReason = reason;
    if (view->snapshotPending)
        return;
    view->snapshotPending = true;
    const qint64 now      = QDateTime::currentMSecsSinceEpoch();
    const qint64 wait     = qMax<qint64>(400, view->lastSnapshotMs + 1500 - now);
    QPointer<QTextBrowser> guard(browser);
    singleShotOwned(static_cast<int>(wait), this, [this, guard] {
        View* v = guard ? viewFor(guard.data()) : nullptr;
        if (!v)
            return;
        v->snapshotPending = false;
        v->lastSnapshotMs  = QDateTime::currentMSecsSinceEpoch();
        const int     number = ++v->snapshotCount;
        const QString dir    = ts3::dataDir() + QStringLiteral("/debug");
        const QString id     = QString::number(reinterpret_cast<quintptr>(guard.data()), 16);
        auto          name   = [&id](int n) { return QStringLiteral("chat_%1_%2.png").arg(id).arg(n, 2, 10, QLatin1Char('0')); };
        QDir().mkpath(dir);
        guard->grab().save(dir + QLatin1Char('/') + name(number));
        if (number > 30)
            QFile::remove(dir + QLatin1Char('/') + name(number - 30));
        ts3::log(QStringLiteral("[test] snapshot %1 (%2)").arg(name(number), v->snapshotReason));
    });
#else
    Q_UNUSED(browser);
    Q_UNUSED(reason);
#endif
}

QString ChatIntegration::dumpWidgetTree() const
{
    QString out;
    std::function<void(const QWidget*, int)> dump = [&](const QWidget* w, int depth) {
        out += QString(depth * 2, QLatin1Char(' ')) + QString::fromLatin1(w->metaObject()->className());
        if (!w->objectName().isEmpty())
            out += QStringLiteral(" #") + w->objectName();
        out += QStringLiteral(" [%1,%2 %3x%4]%5").arg(w->x()).arg(w->y()).arg(w->width()).arg(w->height()).arg(w->isVisible() ? QString() : QStringLiteral(" hidden"));
        if (auto* bar = qobject_cast<const QTabBar*>(w)) {
            QStringList tabs;
            for (int i = 0; i < bar->count(); ++i)
                tabs << bar->tabText(i);
            out += QStringLiteral(" tabs=") + tabs.join(QStringLiteral(" | ")) + QStringLiteral(" current=") + QString::number(bar->currentIndex());
        }
        if (auto* tb = qobject_cast<const QTextBrowser*>(w)) {
            int links = 0, previews = 0;
            for (QTextBlock block = tb->document()->begin(); block.isValid(); block = block.next()) {
                for (auto it = block.begin(); !it.atEnd(); ++it) {
                    const QTextCharFormat cf = it.fragment().charFormat();
                    if (isTs3FileAnchor(cf))
                        ++links;
                    if (!previewKeyOf(cf).isEmpty())
                        ++previews;
                }
            }
            out += QStringLiteral(" blocks=%1 ts3fileLinks=%2 previews=%3 tracked=%4").arg(tb->document()->blockCount()).arg(links).arg(previews).arg(m_views.contains(const_cast<QTextBrowser*>(tb)) ? 1 : 0);
        }
        out += QLatin1Char('\n');
        for (QObject* child : w->children()) {
            if (auto* cw = qobject_cast<QWidget*>(child))
                dump(cw, depth + 1);
        }
    };
    for (QWidget* top : QApplication::topLevelWidgets()) {
        if (top->isVisible())
            dump(top, 0);
    }
    return out;
}

// ============================================================================================
// 2.2 album: the document helpers above, for chatalbums.cpp
// ============================================================================================

QString ChatIntegration::resourceName(const QString& id)
{
    return kScheme + id;
}

QString ChatIntegration::objectIdOf(const QTextCharFormat& format)
{
    return previewKeyOf(format);
}

bool ChatIntegration::isOwnSeparator(QTextDocument* document, int position)
{
    return isOurSeparator(document, position);
}

bool ChatIntegration::isFileAnchor(const QTextCharFormat& format)
{
    return isTs3FileAnchor(format);
}

bool ChatIntegration::atBottom(QTextBrowser* browser)
{
    return isAtBottom(browser);
}

// ============================================================================================
// 2.2 reply
// ============================================================================================

void ChatIntegration::replyToLatest()
{
    if (m_replies)
        m_replies->replyToLatest();
}

// ============================================================================================
// 2.3.4: links in TS Media's own lines that the plugin handles (the newer-version hint)
// ============================================================================================

// ---- 2.5 GIFs --------------------------------------------------------------------------------------------------------

void ChatIntegration::setGifs(GifLibrary* gifs)
{
    m_gifs = gifs;
    EmojiInput* input = m_emoji ? m_emoji->input() : nullptr;
    if (!input)
        return;
    if (!gifs) {
        input->setGifHostFactory(nullptr);
        return;
    }
    const QPointer<ChatIntegration> self(this);
    input->setGifHostFactory([self](QTextEdit* edit) -> gifs::Host {
        if (!self || !self->m_gifs || !edit)
            return {};
        const QPointer<QTextEdit> guard(edit);
        gifs::HostEnv             env;
        // The input's chat now (the global current connection, the input's chat tab): resolved at opening and again at
        // each click, and compared (design_gifs 6.1).
        env.resolve = [self, guard](ChatTarget* target) {
            if (!self || !guard)
                return false;
            return self->resolveTarget(guard.data(), target);
        };
        env.describe = [self](const ChatTarget& target) { return self ? self->describeTarget(target) : QString(); };
        env.replyLead = [self](const ChatTarget& target) { return self && self->m_replies ? self->m_replies->leadFor(target) : QString(); };
        env.replySent = [self](const ChatTarget& target) {
            if (self && self->m_replies)
                self->m_replies->sentWithFiles(target);
        };
        env.chatTabs = self->chatTabBarFor(edit);
        return self->m_gifs->makeHost(env);
    });
}

void ChatIntegration::closeGifPicker()
{
    if (EmojiInput* input = m_emoji ? m_emoji->input() : nullptr)
        input->closeGifPicker();
}

// Save to GIFs / Remove from GIFs for a GIF the chat shows (design_gifs 7): only what is already on this PC.
void ChatIntegration::addGifMenu(QMenu* menu, const QString& key, const QUrl& webUrl, const linkpreview::Target& webTarget,
                                 const std::function<QWidget*()>& viewport)
{
    const MediaEntry* e = m_core->entry(key);
    if (!m_gifs || !e || m_gifs->state() != GifLibrary::State::Ok)
        return;
    gifs::ChatGifFacts facts;
    facts.web           = webUrl.isValid() && webTarget.isValid();
    facts.kind          = e->kind;
    facts.ready         = e->state == MediaState::Ready;
    facts.gone          = !isPreviewActionable(*e);
    facts.size          = static_cast<qint64>(e->link.size);
    facts.webpName      = e->link.fileName.endsWith(QLatin1String(".webp"), Qt::CaseInsensitive);
    facts.animates      = m_media && facts.ready && m_media->animates(key);
    facts.loop          = e->link.loop;
    facts.spoilerHidden = m_core->isSpoilerHidden(key);
    const gifs::ChatGifVerdict verdict = gifs::chatGifOf(facts);
    if (verdict.type == gifs::ChatGif::None || verdict.type == gifs::ChatGif::TooBig)
        return;
    QPointer<GifLibrary> lib(m_gifs);
    // Already in the list: the item removes it.
    const gifs::Item* existing = verdict.type == gifs::ChatGif::Link ? m_gifs->findLink(webTarget.key, gifs::pidOf(webTarget))
                                                                      : m_gifs->findFile(e->link.sha256);
    if (existing) {
        const QString id = existing->id;
        menu->addAction(i18n::t("Remove from &GIFs"), this, [this, lib, id, viewport] {
            if (lib && lib->remove(id))
                showFeedback(viewport(), i18n::t("Removed from GIFs"), false);
        });
        return;
    }
    if (verdict.type == gifs::ChatGif::FileNotReady) {
        menu->addAction(i18n::t("Save to &GIFs (download it first)"))->setEnabled(false); // the menu's Download is right there
        return;
    }
    if (verdict.type == gifs::ChatGif::Link) {
        const QString             href   = webUrl.toString(QUrl::FullyEncoded);
        const linkpreview::Target target = webTarget;
        const bool                spoiler = e->link.spoiler; // a spoiler, or a page marked for adults: kept covered
        const gifs::Kind          kind    = verdict.kind;
        menu->addAction(i18n::t("Save to &GIFs"), this, [this, lib, href, target, key, spoiler, kind, viewport] {
            QString    message;
            const bool ok = lib && lib->saveLink(href, target, key, spoiler, kind, &message);
            showFeedback(viewport(), message, !ok);
        });
        return;
    }
    menu->addAction(i18n::t("Save to &GIFs"), this, [this, lib, key, viewport] {
        if (!lib)
            return;
        QString message;
        if (!lib->saveFile(key, &message)) {
            showFeedback(viewport(), message, message != i18n::t("Already in your GIFs"));
            return;
        }
        // The copy runs on the library's worker: its outcome at the pointer when it is done.
        auto* once = new QObject(this);
        connect(lib.data(), &GifLibrary::saveFinished, once, [this, once, viewport](const QString&, bool ok, const QString& text) {
            showFeedback(viewport(), text, !ok);
            once->deleteLater();
        });
    });
}

void ChatIntegration::setOwnLinkHandler(std::function<bool(const QString& href, bool activate)> handler)
{
    m_ownLinkHandler = std::move(handler);
    m_ownLinkPressed.clear();
    m_ownLinkBrowser = nullptr;
    m_ownLinkDouble  = false;
}

// Decided at the press: only a "#tsmupd-" link in TS Media's own row (a user's message never is one)
// that the handler takes for its own (this load's nonce). Then the press, a double click and the release
// are all taken, so TeamSpeak never opens it; the release runs it when it is still over the same link
// (once: the release that ends a double click doesn't run it again). Anything else (a stale or foreign
// link, the keyboard) reaches TeamSpeak, which opens the releases page.
bool ChatIntegration::filterOwnLink(QObject* watched, QEvent* event)
{
    const QEvent::Type type = event->type();
    if (type != QEvent::MouseButtonPress && type != QEvent::MouseButtonDblClick && type != QEvent::MouseButtonRelease)
        return false;
    auto* me = static_cast<QMouseEvent*>(event);
    if (me->button() != Qt::LeftButton)
        return false;
    if (type == QEvent::MouseButtonRelease) {
        if (m_ownLinkPressed.isEmpty())
            return false;
        QTextBrowser* browser = browserForViewport(watched);
        if (!browser || browser != m_ownLinkBrowser)
            return false;
        const QString pressed = m_ownLinkPressed;
        const bool    again   = m_ownLinkDouble;
        m_ownLinkPressed.clear();
        m_ownLinkBrowser = nullptr;
        m_ownLinkDouble  = false;
        if (!again && m_ownLinkHandler && browser->anchorAt(me->pos()) == pressed)
            m_ownLinkHandler(pressed, true);
        return true;
    }
    m_ownLinkPressed.clear(); // a press elsewhere: an earlier one that never got its release is forgotten
    m_ownLinkBrowser = nullptr;
    m_ownLinkDouble  = false;
    QTextBrowser* browser = m_ownLinkHandler ? browserForViewport(watched) : nullptr;
    if (!browser)
        return false;
    const QString href = browser->anchorAt(me->pos());
    if (!href.contains(QLatin1String("#tsmupd-")) || !layoutdoc::ownPrintLink(browser->cursorForPosition(me->pos()).block(), href)
        || !m_ownLinkHandler(href, false))
        return false;
    m_ownLinkPressed = href;
    m_ownLinkBrowser = browser;
    m_ownLinkDouble  = type == QEvent::MouseButtonDblClick;
    return true;
}

// ============================================================================================
// Chat redesign
// ============================================================================================

// ============================================================================================
// 2.4 link previews
// ============================================================================================

bool ChatIntegration::isLinkPreviewKey(const QString& key) const
{
    return m_links && m_links->ownsKey(key);
}

QSizeF ChatIntegration::linkPreviewObject(QTextBrowser* browser, const QString& key)
{
    QSize size;
    m_recordStills = DarkMode::isActive(); // 2.7.2 (D1): the stills it is drawn from, while dark mode is on
    m_recorded.clear();
    const QImage img = renderFor(browser, key, &size);
    m_recordStills = false;
    if (img.isNull())
        return {};
    View*                    view = viewFor(browser);
    const QVector<KeptStill> kept = view ? keptAfterDraw(*view, key) : QVector<KeptStill>();
    if (ChatScale* scaler = chatScale(browser)) // 2.5 zoom: booked for the chat's picture budget (2.7.2: its kept stills too)
        scaler->putPicture(kScheme + key, paddedPixmap(img, scaleOf(browser).displayRatio()), ChatScale::Media, keptBytes(kept));
    else
        browser->document()->addResource(QTextDocument::ImageResource, QUrl(kScheme + key), paddedPixmap(img, scaleOf(browser).displayRatio()));
    if (view) {
        if (kept.isEmpty())
            view->keptStills.remove(key);
        else
            view->keptStills.insert(key, kept);
        view->resourced.insert(key);
    }
    return QSizeF(size.width(), size.height() + kGapTop + kGapBottom); // 2.5 zoom: du (linkdoc makes it du x s)
}

QString ChatIntegration::reactableKeyIn(QTextBrowser* browser, int block)
{
    if (!browser || !m_reactions)
        return {};
    const QTextBlock b = browser->document()->findBlockByNumber(block);
    for (auto it = b.begin(); !it.atEnd(); ++it) {
        const QString key = previewKeyOf(it.fragment().charFormat());
        if (!key.isEmpty() && m_reactions->canReactTo(browser, key))
            return key;
    }
    return {};
}

QVector<QRectF> ChatIntegration::mediaRectsIn(QTextBrowser* browser, int block) const
{
    QVector<QRectF> rects;
    if (!browser)
        return rects;
    const QTextBlock b = browser->document()->findBlockByNumber(block);
    if (!b.isValid() || !b.isVisible())
        return rects;
    for (auto it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment   f  = it.fragment();
        const QTextCharFormat cf = f.charFormat();
        if (!f.isValid() || previewKeyOf(cf).isEmpty())
            continue;
        for (int i = 0; i < f.length(); ++i) {
            const QRectF r = previewRect(browser, f.position() + i, contentSizeOf(cf.toImageFormat()));
            if (r.isValid())
                rects.append(r);
        }
    }
    return rects;
}

// ============================================================================================
// 2.7 F5: the saved chat zoom (chatzoom.h)
// ============================================================================================

int ChatIntegration::chatZoom() const
{
    return m_zoom ? m_zoom->zoom() : chatzoom::clampTenths(Settings::instance().chatZoom);
}

int ChatIntegration::chatZoomPercent() const
{
    return m_zoom ? m_zoom->percent() : chatzoom::percentOf(chatZoom(), chatzoom::kDefaultBasePoints);
}

void ChatIntegration::setChatZoom(int tenths)
{
    if (m_zoom)
        m_zoom->setChatZoom(tenths);
}

// ============================================================================================
// 2.7 F6: the chats' effective colours (chatcolors.h)
// ============================================================================================

// 2.7 dark mode: while it is on, the theme's accent goes with every chat's colours (TS Media's lines, the layout's accents).
static chatcolors::Colors withDarkTheme(chatcolors::Colors colors)
{
    if (DarkMode::isActive())
        colors.themeAccent = darkpalette::tokens().accent;
    return colors;
}

chatcolors::Colors ChatIntegration::chatColorsOf(QTextBrowser* browser) const
{
    if (!browser)
        return withDarkTheme(chatcolors::teamSpeakLight());
    if (!m_views.contains(browser))
        return withDarkTheme(chatcolors::fromPalette(browser->palette())); // not one of ours: no cache, no sample
    chatcolors::Cache& c = m_colorCache[browser];
    if (c.valid)
        return withDarkTheme(c.colors);
    // The palette's answer now (a few reads: styleFor runs in paints), with the last sample over it; a background the
    // style sheet paints is sampled a turn later by the owned timer (never inside a paint), which restyles once if that
    // changes the colours.
    c.read(browser->palette());
    if (!c.sampleDone && m_sampleTimer)
        m_sampleTimer->start();
    return withDarkTheme(c.colors);
}

chatcolors::Colors ChatIntegration::visibleChatColors() const
{
    QTextBrowser* chat = visibleChatBrowser();
    return chat ? chatColorsOf(chat) : withDarkTheme(chatcolors::teamSpeakLight());
}

void ChatIntegration::invalidateColors(QTextBrowser* browser)
{
    const auto it = m_colorCache.find(browser);
    if (it != m_colorCache.end())
        it->invalidate();
}

void ChatIntegration::sampleColors()
{
    if (sampleWaiting()) {
        // A picture background the palette didn't know, or a new one: every chat module and TS Media's lines follow it
        // (rare: a skin or style change; never a font change, review fix).
        refreshAll();
        emit chatColorsChanged(); // 2.7 dark mode: the Settings window's preview too (review fix)
    }
}

bool ChatIntegration::sampleWaiting()
{
    bool changed = false;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        QTextBrowser* b = it->browser;
        if (!b)
            continue;
        const auto cached = m_colorCache.find(b);
        if (cached == m_colorCache.end() || !cached->valid || cached->sampleDone)
            continue;
        // Compared with the colours handed out since the last read (the earlier sample over the new palette): an unchanged
        // background restyles nothing.
        if (cached->takeSample(chatcolors::sampleBackground(b)))
            changed = true;
    }
    return changed;
}

void ChatIntegration::beginUnload(bool teamSpeakClosing)
{
    m_unloading   = true;
    m_unloadDraws = !teamSpeakClosing;
#ifdef TSMEDIA_TESTHOOKS
    int waiting = 0, older = 0;
    for (auto it = m_views.cbegin(); it != m_views.cend(); ++it) {
        waiting += it->lookPending ? 1 : 0;
        older += it->lookOld.size();
    }
    ts3::log(QString::fromLatin1("[test] look: unload (%1): %2 chats wait for the look, %3 pictures in an older look")
                 .arg(teamSpeakClosing ? QString::fromLatin1("TeamSpeak's Quit, nothing drawn") : QString::fromLatin1("Disable or Reload"))
                 .arg(waiting)
                 .arg(older));
#endif
    if (!teamSpeakClosing)
        return;
    // TeamSpeak's Quit: nothing of ours is drawn while TeamSpeak tears its windows down (the documents go with it).
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        it->lookPending = false;
        it->lookOld.clear();
    }
}

void ChatIntegration::themeChanged()
{
    if (m_unloading && !m_unloadDraws)
        return; // TeamSpeak's Quit (dark mode says nothing then either)
    // 2.7.1 dark mode (inside DarkMode's place bracket). The colours first, read and sampled now (outside any paint): a
    // sample of the look before would win over the new palette until the sampler's next turn (chatcolors::Cache), and with
    // every chat sampled here that turn finds nothing to do (no refreshAll after a toggle any more).
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (QTextBrowser* b = it->browser) {
            chatcolors::Cache& c = m_colorCache[b];
            c.invalidate();
            c.read(b->palette());
        }
    }
    sampleWaiting();
    // Then the layout's environment (the bubbles the cards are drawn on), the text spoilers' bars, TS Media's lines.
    if (m_layout)
        m_layout->themeChanged();
    if (m_textSpoilers)
        m_textSpoilers->themeChanged();
    updateLineColors();
    // The pictures: visible chats now, hidden ones before their first paint (their Show) or at the unload.
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        QTextBrowser* b = it->browser;
        if (!b)
            continue;
        if (b->isVisible())
            redrawForLook(b, true, "now");
        else
            it->lookPending = true;
    }
    if (m_replies)
        m_replies->themeChanged();
    emit chatColorsChanged(); // the Settings window's line preview
}

void ChatIntegration::updateLineColors(QTextBrowser* chat) const
{
    QTextBrowser* b = chat ? chat : visibleChatBrowser();
    if (!b)
        return; // no chat known: the colours stay (TeamSpeak's white chat until the first one)
    ts3::setLineColors(chatcolors::lineColors(chatColorsOf(b), Settings::instance().chatLineColor));
}
