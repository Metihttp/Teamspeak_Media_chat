// Test builds only: see selftest.h. Commands (one JSON object per line of selftest_script.txt):
//   wait {ms}                       pause
//   log {text}                      a marker line in TeamSpeak's log
//   upload {files}                  Core::uploadFiles to the visible chat (the 2.1 path)
//   send {files, caption, album, spoiler:[i...], quality:"original|auto|1080|720|480", repeat}
//                                   Core::send to the visible chat (repeat: that many sends right away)
//   compose {files, caption}        opens the send window for the visible chat (caption: prefilled)
//   compose.set {caption, album, spoiler:[i...], quality:[[i,q]...]}
//   compose.wait {timeout}          until its thumbnails are made
//   compose.grab {name}  compose.log  compose.send (presses Send)  compose.cancel
//   settings.grab {prefix}          opens Settings, grabs every page of the sidebar, closes it (2.7: the Cancel button)
//   snap {name, all}                grabs the visible chat (all: every chat view)
//   grabmain {name}                 grabs TeamSpeak's main window
//   jobs  entries {match}           logs upload jobs / media entries
//   waitidle {timeout}              until no upload is preparing, compressing, uploading or posting
//   reveal {name}  play {name}  download {name}  viewer {name}
//   viewer.grab {name}  viewer.key {key: Space|Right|Left|Escape|Return}  viewer.close
//   clearcache  cancel  sendoriginal  dump  menus  windows
//   faketailzero {n}                2.3.2: the next n tail checks of sent files see zeros (as on a TeaSpeak server still
//                                   receiving the upload; also selftest_options.txt "fake_tail_zero=<n>")
//   setting {key, value}            a few Settings values (see below), saved and applied
//   connect {nick, identity}        a new server tab to 127.0.0.1:9987 (2.7 live: identity = one of the client's own
//                                   identities by name; empty: the default)
//   tree.menu {nick}  tree.dump     2.7 live: a client's context menu in the visible channel tree; the tree's rows
//   selectrow {object, text}        2.7 live: a list row of a visible window (by objectName prefix) made current
//   msgmenu {find, nth}             2.7 live: the keyboard's menu (Menu key, Shift+F10) on a message of the visible chat
//   combo {object, name, text}      2.7 live: a combo box of a visible window (e.g. Options > Design's style sheet), chosen
//   focus                           2.7 live: the widget with the keyboard focus
//   resize {object, w, h}  closewin {object}   2.7 live: a top-level window resized, or closed as its X does
//   focuschain {object, max, all}   2.7 live: a window's focus chain from its focus widget on
//   say {text, sch}                 a raw channel message (no flood governor); 2.7 live: sch = another server tab's
//                                   connection to send from (that tab stays hidden)
//   quit                            TeamSpeak's own Quit action (Ctrl+Q), queued
// Part 2 of the 2.2 live test:
//   react {name, reaction, emoji, times, gapMs}   toggles a reaction of the newest entry named so (PeerHub::toggle);
//                                   reaction: a v1 index 0..5, or emoji: any emoji (text or wire code)
//   reactmany {count, reaction, emoji} one toggle on each of the newest <count> media of this server, at once
//   reactions {name}                logs the reaction view of an entry
//   textreact {text, reaction, emoji}  2.3: toggles a reaction on the newest message of the visible chat containing text
//   textreactions {text}            2.3: logs that message's key, whether it has a row, and its reactions
//   peers                           logs the presence summary of the visible chat and PeerHub's diagnostics
//   selfvar {var, value}  vars      sets / logs our client variables (CLIENT_INPUT_MUTED = 6, ...)
//   command {text}                  /tsmedia <text> (ts3plugin_processCommand)
//   menuitem {id, nick}             a plugin menu item (ts3plugin_onMenuItemEvent), on a client by nickname
//   settings.tab {name}             opens Settings on the page whose name contains name (2.7: "General" is "Chat")
//   settings.click {name}           2.7: a button of Settings by accessible name or text ('&' ignored), e.g. the chat text size's
//                                   "Smaller chat text", "Larger chat text", "Reset the chat text size to 100%"
//   grabobj {object, name}          grabs a visible top-level window by objectName (prefix)
//   textdump {object, name}         writes the texts of a top-level window's text boxes to debug/<name>.txt
//   clipboard {name}                writes the clipboard text to debug/<name>.txt
//   toast {name}                    grabs the upload toast of the visible chat
//   click {..., object}             as above; also by window objectName, '&' ignored in button texts
// 2.3 live pass A (runPart6):
//   avatar {action: info|set|clear, file}   our avatar on this (localhost) server: set uploads file as TeamSpeak does
//                                   ("/avatar" in channel 0) and sets CLIENT_FLAG_AVATAR to its MD5; clear empties the
//                                   flag and deletes the server's file; info logs every client of our channel
//                                   (getAvatar, the flag) and the chat layout's avatars
//   textrow {text, nth, emoji, add, tip, click, hover}   the reaction row of a message (newest containing text):
//                                   hover the message, then the pill of emoji (or the add pill): its tool tip, a click
//   setting {key: chatBubbles}      also the 2.3 bubbles (2.3.1: chatOwnRight, your messages on the right)
//   winsize {w, h, chat}            the main window's size and the chat pane's height (the second test client only)
// 2.3.4 newer-version hint:
//   hint.inject {version, inChannel}  as if a peer's hello named that version (Updater::notePeerVersion)
//   hint.click                      a left click on the newest hint link of the visible chat (runPart6)
// 2.5 zoom live pass:
//   chat.zoom {steps}               2.7: the saved chat zoom by steps of 1 pt (ChatIntegration::setChatZoom, like the Settings
//                                   row; 0: only report the font, scale, passes and holds); the wheel's path is chat.wheel
// 2.7 Part B (selftestv27b.cpp): contacts.mark {uid}, contacts.state, chat.colors, reply.bar
//   chat.wheel {steps, ms, delta}   a Ctrl + wheel gesture: QWheelEvents with Ctrl on the chat's viewport, one per ms
//   key {..., shortcut: true}       the key offered to the application's shortcuts first (keys Plus, Minus, Equal too)
//   settings.combo {text, value}    a combo box of Settings by accessible name: reported, or value picked
//   settings.button {name}          ok, restore or cancel clicked (2.7: in either of the bar's two button boxes)
//   fontdlg {pt, family}            the open QFontDialog (Options > Chat > Change Font): that font, then OK
// 2.6 chat proxy (design 9.5; the live run's test proxy only, never the author's real settings):
//   proxy.state                     mode, generation, health, the Windows status, the bridge's counters and the diagnostic
//                                   info's lines
//   proxy.set {on, whenOff: system|direct, type: socks5|http, host, port, user, password}
//                                   changes the saved chat proxy as the window's OK does (Control::save): the fields given
//                                   replace the saved ones; a password is sealed for the resulting endpoint (empty: none);
//                                   another type, host, port or user without a password drops the saved one (S7). The
//                                   echo of the line shows the password as *** (selftestecho.h, S18)
//   proxy.toggle {to: on|off, origin: hotkey|menu|command|settings}   turnOn / turnOff, or toggle (default: the hotkey)
//   proxy.test                      the window's Test with the saved values (the script waits for it); logs the result
//   proxy.find                      Find my VPN app (the script waits for it); logs the ports that answered
//   proxy.records {client: f|u|p|t, n}  the session bridge's records (host names: test builds only; no secrets)
//   ytplayer.netlog {path}          the next YouTube player environment gets --log-net-log=<path> (S16; through
//                                   WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS, so a path naming "proxy" is refused; empty
//                                   path: off). It takes effect when the engine is made again (after a chat proxy on/off,
//                                   or 60 s after the last player closed)
//   where {widest}                  also the horizontal scroll range, the view and the document width; widest: the
//                                   blocks reaching farthest right (and their widest picture)

#ifdef TSMEDIA_TESTHOOKS

#include "selftest.h"

#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QHelpEvent>
#include <QToolTip>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDialog>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget> // 2.7 F3: the Settings window's sidebar
#include <QMap>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QStackedWidget> // 2.7 F3: the Settings window's pages
#include <QTabBar>
#include <QTabWidget>
#include <QAbstractTextDocumentLayout>
#include <QClipboard>
#include <QCryptographicHash>
#include <QContextMenuEvent>
#include <QHash>
#include <QMouseEvent>
#include <QTextLayout>

#include <algorithm>
#include <cmath>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTextEdit>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextFragment>
#include <QTimer>
#include <QCursor>
#include <QUrl>
#include <QWheelEvent>

#include <functional>

// QtGui's own (exported, the path QTest uses): a key offered to the application's shortcuts as real input is.
Q_GUI_EXPORT bool qt_sendShortcutOverrideEvent(QObject* o, ulong timestamp, int k, Qt::KeyboardModifiers mods, const QString& text, bool autorep, ushort count);

#include "autolinkdoc.h"   // 2.7.5 live: bare web addresses as links (AUTOLINK, link.click)
#include "chatautolink.h"  // 2.7.5 live: autolink.dump
#include "chatavatars.h"   // 2.3 live pass A: avatar file names
#include "chatemoji.h"     // part 3: HD emoji counts
#include "chatinput.h"     // 2.2.1: TeamSpeak's placeholder in the chat input
#include "chatintegration.h"
#include "loadhold.h" // 2.7.1: the chats command reads a chat's load hold
#include "chatscale.h"       // 2.5 zoom live pass: passes and holds per chat
#include "chatpolls.h"     // 2.3 poll: the poll.* commands
#include "chatlinkpreviews.h" // 2.4 link previews: the links.* commands
#include "linkpreview/announcement.h" // 2.4 live pass A: lp.forge
#include "linkpreview/linkurl.h"
#include "linkpreview/lphub.h"
#include "linkpreview/previewstore.h"
#include "linkpreview/senderpipeline.h"
#include "pluginlink.h"
#include "textreact.h"
#include "chatreactions.h" // part 3: the add-reaction button
#include "chattextreactions.h" // 2.3 text reactions
#include "textreactdoc.h"      // 2.3 text reactions
#include "textreacthub.h"      // 2.3 text reactions
#include "composedialog.h"
#include "emojiformat.h"   // part 3
#include "actionbar.h"     // part 4: the chat redesign's action bar
#include "chatlayout.h"    // part 4
#include "emojiinput.h"    // part 4: TeamSpeak's emoji button taken over
#include "emojipicker.h"   // 2.5 GIFs: the picker's pages
#include "giflibrary.h"    // 2.5 GIFs
#include "gifpanel.h"      // 2.5 GIFs: the tab's grid
#include "layoutbubbles.h" // 2.3.1 live test: the bubbles as laid out (ownplaces)
#include "layoutdoc.h"     // part 4: chips
#include "layoutformat.h"  // part 4
#include "darkchat.h"      // 2.7.1 live test: colours dark mode keeps for its way back (DARKORIG)
#include "micbutton.h"     // part 5: the chat input's microphone
#include "reactionart.h"   // part 3: rx::addButtonRect
#include "voicecontroller.h" // part 5
#include "voicepanel.h"      // part 5
#include "replydoc.h"      // part 3: messages and reply lines as the plugin reads them
#include "core.h"
#include "emojidata.h" // 2.2 emoji: reactions with any emoji
#include "inlinemedia.h"
#include "peerhub.h"
#include "settings.h"
#include "settingswidgets.h" // 2.7 live: LinePreview
#include "ts3api.h"
#include "update/updater.h" // 2.3.4: hint.inject
#include "proxy/bridge.h"     // 2.6 chat proxy: the proxy.* commands
#include "proxy/control.h"
#include "proxy/findrun.h"
#include "proxy/protect.h"
#include "proxy/proxydiag.h"
#include "proxy/router.h"
#include "proxy/testrun.h"
#include "selftestecho.h"     // 2.6: the echo shows a password as ***
#include "settingsdialog.h" // 2.7.3 (M2): the Settings window's pages

// plugin.cpp's entry points, called the way TeamSpeak calls them (same DLL).
extern "C" int  ts3plugin_processCommand(uint64 serverConnectionHandlerID, const char* command);
extern "C" void ts3plugin_onMenuItemEvent(uint64 serverConnectionHandlerID, enum PluginMenuType type, int menuItemID, uint64 selectedItemID);
extern "C" void ts3plugin_onHotkeyEvent(const char* keyword);

namespace {

QString withoutMnemonic(QString text)
{
    text.remove(QLatin1Char('&'));
    return text;
}

QWidget* topLevelByObject(const QString& prefix)
{
    for (QWidget* w : QApplication::topLevelWidgets()) {
        if (w->isVisible() && w->objectName().startsWith(prefix))
            return w;
    }
    return nullptr;
}

void writeDebugText(const QString& name, const QString& text)
{
    QDir().mkpath(ts3::dataDir() + QString::fromLatin1("/debug"));
    QFile file(ts3::dataDir() + QString::fromLatin1("/debug/") + name + QString::fromLatin1(".txt"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(text.toUtf8());
}

bool isLocal(uint64 sch)
{
    QString host;
    quint16 port = 0;
    return ts3::isConnected(sch) && ts3::getServerAddress(sch, &host, &port)
        && (host == QLatin1String("127.0.0.1") || host == QLatin1String("localhost") || host == QLatin1String("::1"));
}

void say(const QString& text)
{
    ts3::log(QString::fromLatin1("[test] script: ") + text);
}

// 2.5 GIFs: a uid in the log as a short hash.
QString hashedUid(const QString& uid)
{
    return uid.isEmpty() ? QString::fromLatin1("-")
                         : QString::fromLatin1(QCryptographicHash::hash(uid.toUtf8(), QCryptographicHash::Sha256).toHex().left(8));
}

} // namespace

// 2.5 GIFs: the live-test commands of the emoji picker's GIFs tab (design_gifs 11).
QString SelfTest::runGifs(const QString& cmd, const QJsonObject& c)
{
    GifLibrary* lib   = GifLibrary::instance();
    EmojiInput* input = m_chat->emoji() ? m_chat->emoji()->input() : nullptr;
    if (!lib || !input)
        return QString::fromLatin1("%1: no GIF library").arg(cmd);
    const auto stateName = [lib] {
        switch (lib->state()) {
        case GifLibrary::State::Ok:
            return QString::fromLatin1("ok");
        case GifLibrary::State::ReadOnly:
            return QString::fromLatin1("read-only");
        case GifLibrary::State::Unavailable:
            break;
        }
        return QString::fromLatin1("unavailable");
    };
    if (cmd == QLatin1String("gifs.list")) {
        int links = 0, files = 0;
        for (const gifs::Item& item : lib->items())
            (item.source == gifs::Source::Link ? links : files) += 1;
        return QString::fromLatin1("list %1 (links %2, files %3), unconfirmed %4, copies %5 bytes, state %6")
            .arg(lib->count())
            .arg(links)
            .arg(files)
            .arg(lib->unconfirmedCount())
            .arg(lib->copyBytes())
            .arg(stateName());
    }
    if (cmd == QLatin1String("gifs.open")) {
        QTextEdit* edit = nullptr;
        for (const QPointer<QWidget>& w : m_chat->m_inputs) {
            if (auto* e = qobject_cast<QTextEdit*>(w.data()); e && e->isVisible())
                edit = e;
        }
        if (!edit)
            return QString::fromLatin1("open: no visible chat input");
        const bool    key = c.value(QString::fromLatin1("by")).toString() == QLatin1String("key");
        QElapsedTimer clock; // live pass: the opening and its first paint, on the GUI thread
        clock.start();
        input->openPicker(edit, key ? EmojiInput::Opener::Keyboard : EmojiInput::Opener::Mouse);
        EmojiPicker* picker = input->picker();
        const qint64 opened = clock.elapsed();
        if (picker)
            picker->repaint();
        if (picker && picker->gifPanel() && picker->page() == EmojiPicker::Page::Gifs)
            picker->gifPanel()->grid()->repaint();
        return QString::fromLatin1("open by %1: picker %2, GIFs tab %3, page %4; open %5 ms, open + paint %6 ms, %7 items, %8 thumbnail decodes")
            .arg(key ? QString::fromLatin1("key") : QString::fromLatin1("mouse"))
            .arg(picker ? 1 : 0)
            .arg(picker && picker->hasGifHost() ? 1 : 0)
            .arg(picker && picker->page() == EmojiPicker::Page::Gifs ? QString::fromLatin1("gifs") : QString::fromLatin1("emoji"))
            .arg(opened)
            .arg(clock.elapsed())
            .arg(lib->count())
            .arg(lib->thumbnailDecodes());
    }
    if (cmd == QLatin1String("gifs.items")) {
        // Live pass: every item in display order (test data only: the link's host or the file's name, never a URL).
        QStringList out;
        int         n = 0;
        for (const gifs::Item& item : lib->items()) {
            out << QString::fromLatin1("#%1 %2/%3/%4 thumb %5 anim %6 size %7 %8x%9 d %10%11%12%13 \"%14\"")
                       .arg(n++)
                       .arg(item.source == gifs::Source::Link ? QString::fromLatin1("link") : QString::fromLatin1("file"))
                       .arg(item.kind == gifs::Kind::Loop ? QString::fromLatin1("loop") : item.kind == gifs::Kind::Webp ? QString::fromLatin1("webp") : QString::fromLatin1("gif"))
                       .arg(item.how == gifs::How::Saved ? QString::fromLatin1("saved") : QString::fromLatin1("sent"))
                       .arg(item.thumb.isEmpty() ? 0 : 1)
                       .arg(item.anim.isEmpty() ? 0 : 1)
                       .arg(item.size)
                       .arg(item.width)
                       .arg(item.height)
                       .arg(item.durationMs)
                       .arg(item.spoiler ? QString::fromLatin1(" spoiler") : QString())
                       .arg(item.plain ? QString::fromLatin1(" plain") : QString())
                       .arg(lib->isUnconfirmed(item.id) ? QString::fromLatin1(" unconfirmed") : QString())
                       .arg(item.source == gifs::Source::Link ? lib->hostOf(item) : item.name);
        }
        return QString::fromLatin1("items %1: %2").arg(lib->count()).arg(out.join(QString::fromLatin1(" | ")));
    }
    if (cmd == QLatin1String("gifs.pickers")) {
        // Live pass: every emoji picker shown (the chat input's, React mode's, the send window's) and its parts.
        QStringList out;
        for (QWidget* w : QApplication::topLevelWidgets()) {
            auto* p = qobject_cast<EmojiPicker*>(w);
            if (!p || !p->isVisible())
                continue;
            QStringList parts;
            for (QObject* o : p->children()) {
                auto* child = qobject_cast<QWidget*>(o);
                if (child && child->isVisible())
                    parts << QString::fromLatin1("%1#%2@%3,%4 %5x%6")
                                 .arg(QString::fromLatin1(child->metaObject()->className()), child->objectName())
                                 .arg(child->x())
                                 .arg(child->y())
                                 .arg(child->width())
                                 .arg(child->height());
            }
            out << QString::fromLatin1("%1 %2x%3 at %4,%5 dpr %6, GIFs tab %7, page %8, switch %9: %10")
                       .arg(p->objectName())
                       .arg(p->width())
                       .arg(p->height())
                       .arg(p->x())
                       .arg(p->y())
                       .arg(p->devicePixelRatioF())
                       .arg(p->hasGifHost() ? 1 : 0)
                       .arg(p->page() == EmojiPicker::Page::Gifs ? QString::fromLatin1("gifs") : QString::fromLatin1("emoji"))
                       .arg(p->pageSwitch() && p->pageSwitch()->isVisible() ? 1 : 0)
                       .arg(parts.join(QString::fromLatin1(", ")));
        }
        return QString::fromLatin1("pickers %1: %2").arg(out.size()).arg(out.join(QString::fromLatin1(" || ")));
    }
    if (cmd == QLatin1String("gifs.trigger")) {
        // Live pass: a QAction by objectName in any shown window (the send window's emoji action, tsmediaEmojiAction).
        const QString name = c.value(QString::fromLatin1("object")).toString();
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (!w->isVisible())
                continue;
            for (QAction* a : w->findChildren<QAction*>()) {
                if (a->objectName() == name) {
                    a->trigger();
                    return QString::fromLatin1("trigger: %1 in %2").arg(name, w->objectName());
                }
            }
        }
        return QString::fromLatin1("trigger: no action ") + name;
    }
    if (cmd == QLatin1String("gifs.box")) {
        // Live pass: the message box shown (Clear cache, Remove all GIFs): its texts, a grab, and a button clicked (queued).
        for (QWidget* w : QApplication::topLevelWidgets()) {
            auto* box = qobject_cast<QMessageBox*>(w);
            if (!box || !box->isVisible())
                continue;
            QStringList buttons;
            QAbstractButton* chosen = nullptr;
            for (QAbstractButton* b : box->buttons()) {
                buttons << withoutMnemonic(b->text());
                if (withoutMnemonic(b->text()) == c.value(QString::fromLatin1("click")).toString())
                    chosen = b;
            }
            const QString grab = c.value(QString::fromLatin1("name")).toString().isEmpty() ? QString() : saveGrab(box, c.value(QString::fromLatin1("name")).toString());
            if (chosen)
                QMetaObject::invokeMethod(chosen, "click", Qt::QueuedConnection);
            return QString::fromLatin1("box: \"%1\" / \"%2\" [%3]%4 %5")
                .arg(box->text(), box->informativeText(), buttons.join(QString::fromLatin1(", ")),
                     chosen ? QString::fromLatin1(" clicked ") + withoutMnemonic(chosen->text()) : QString(), grab);
        }
        return QString::fromLatin1("box: none shown");
    }
    if (cmd == QLatin1String("gifs.savefile")) {
        // Live pass (L11): Save to GIFs of a Ready TS Media file by name, in this tick (its copy starts on the worker).
        const QString key = findKey(c.value(QString::fromLatin1("name")).toString());
        QString       message;
        const bool    ok = !key.isEmpty() && lib->saveFile(key, &message);
        return QString::fromLatin1("savefile: %1 (%2)").arg(ok ? QString::fromLatin1("started") : QString::fromLatin1("refused"), key.isEmpty() ? QString::fromLatin1("no entry") : message);
    }
    EmojiPicker* picker = input->picker();
    if (!picker)
        return QString::fromLatin1("%1: no picker open").arg(cmd);
    if (cmd == QLatin1String("gifs.tab")) {
        const bool gifsPage = c.value(QString::fromLatin1("page")).toString() == QLatin1String("gifs");
        picker->showPage(gifsPage ? EmojiPicker::Page::Gifs : EmojiPicker::Page::Emoji);
        return QString::fromLatin1("tab %1").arg(gifsPage ? QString::fromLatin1("gifs") : QString::fromLatin1("emoji"));
    }
    if (cmd == QLatin1String("gifs.key")) {
        const QString name = c.value(QString::fromLatin1("name")).toString();
        QWidget*      to   = QApplication::focusWidget() ? QApplication::focusWidget() : picker;
        int           key  = Qt::Key_Return;
        Qt::KeyboardModifiers mods = Qt::NoModifier;
        QString       text;
        if (name == QLatin1String("Space")) {
            key  = Qt::Key_Space;
            text = QString::fromLatin1(" ");
        } else if (name == QLatin1String("Delete")) {
            key = Qt::Key_Delete;
        } else if (name == QLatin1String("Down")) {
            key = Qt::Key_Down;
        } else if (name == QLatin1String("CtrlTab")) {
            key  = Qt::Key_Tab;
            mods = Qt::ControlModifier;
        }
        QKeyEvent override(QEvent::ShortcutOverride, key, mods, text);
        override.ignore();
        QCoreApplication::sendEvent(to, &override);
        QKeyEvent press(QEvent::KeyPress, key, mods, text);
        QCoreApplication::sendEvent(to, &press);
        QKeyEvent release(QEvent::KeyRelease, key, mods, text);
        QCoreApplication::sendEvent(to, &release);
        return QString::fromLatin1("key %1 to %2 (override accepted %3), page %4, picker open %5")
            .arg(name, to ? to->objectName() : QString())
            .arg(override.isAccepted() ? 1 : 0)
            .arg(picker && picker->page() == EmojiPicker::Page::Gifs ? QString::fromLatin1("gifs") : QString::fromLatin1("emoji"))
            .arg(input->picker() ? 1 : 0);
    }
    GifPanel* panel = picker->gifPanel();
    if (cmd == QLatin1String("gifs.state")) {
        // The host's state for the visible input, its fingerprint with the uids hashed.
        ChatTarget t;
        bool       known = false;
        for (const QPointer<QWidget>& w : m_chat->m_inputs) {
            if (w && w->isVisible())
                known = m_chat->resolveTarget(w.data(), &t);
        }
        const gifs::SendState s = lib->stateFor(t, known, QString());
        if (panel)
            panel->refreshState();
        return QString::fromLatin1("state: text %1, files %2 (%3), server chat %4, chat sch %5 server %6 mode %7 partner %8 channel %9; page %10, footer \"%11\"")
            .arg(s.canText ? 1 : 0)
            .arg(s.canFiles ? 1 : 0)
            .arg(s.canText ? s.filesBlocked : s.blocked)
            .arg(s.serverChat ? 1 : 0)
            .arg(s.chat.sch)
            .arg(hashedUid(s.chat.serverUid))
            .arg(s.chat.mode)
            .arg(hashedUid(s.chat.clientUid))
            .arg(s.chat.channelId)
            .arg(picker->page() == EmojiPicker::Page::Gifs ? QString::fromLatin1("gifs") : QString::fromLatin1("emoji"),
                 panel ? panel->footerText() : QString());
    }
    if (!panel)
        return QString::fromLatin1("%1: the GIFs page isn't shown").arg(cmd);
    const int index = c.value(QString::fromLatin1("index")).toInt(-1);
    if (cmd == QLatin1String("gifs.footer")) {
        return QString::fromLatin1("footer: \"%1\" / \"%2\" (danger %3, lines %4)")
            .arg(panel->footerTitle(), panel->footerTextLines().join(QString::fromLatin1("\" + \"")))
            .arg(panel->footerDanger() ? 1 : 0)
            .arg(panel->footerTextLines().size());
    }
    if (cmd == QLatin1String("gifs.click")) {
        // Live pass: a real mouse click on a tile of the grid (left: press + release, which the open guard may refuse;
        // right: the context menu). index -1: an empty point of the grid.
        QWidget*     grid  = panel->grid();
        const QPoint at    = index >= 0 ? grid->mapFrom(panel, panel->tileRect(index).center()) : QPoint(grid->width() / 2, grid->height() - 6);
        const bool   right = c.value(QString::fromLatin1("button")).toString() == QLatin1String("right");
        const bool   guard = panel->pressGuarded();
        if (right) {
            QContextMenuEvent menu(QContextMenuEvent::Mouse, at, grid->mapToGlobal(at), Qt::NoModifier);
            QCoreApplication::sendEvent(grid, &menu);
            QWidget* popup = QApplication::activePopupWidget();
            return QString::fromLatin1("click %1 right at %2,%3: popup %4").arg(index).arg(at.x()).arg(at.y()).arg(popup ? popup->objectName() : QString::fromLatin1("none"));
        }
        const Qt::KeyboardModifiers mods = c.value(QString::fromLatin1("shift")).toInt() != 0 ? Qt::ShiftModifier : Qt::NoModifier;
        const QPointer<QWidget>     alive(grid);
        QMouseEvent press(QEvent::MouseButtonPress, at, grid->mapToGlobal(at), Qt::LeftButton, Qt::LeftButton, mods);
        QCoreApplication::sendEvent(grid, &press);
        if (alive) {
            QMouseEvent release(QEvent::MouseButtonRelease, at, grid->mapToGlobal(at), Qt::LeftButton, Qt::NoButton, mods);
            QCoreApplication::sendEvent(grid, &release);
        }
        EmojiPicker* after = input->picker();
        return QString::fromLatin1("click %1 left at %2,%3: guarded %4; picker open %5, footer \"%6\"")
            .arg(index)
            .arg(at.x())
            .arg(at.y())
            .arg(guard ? 1 : 0)
            .arg(after && after->isVisible() ? 1 : 0)
            .arg(after && after->gifPanel() ? after->gifPanel()->footerTitle() + QString::fromLatin1(" / ") + after->gifPanel()->footerText() : QString());
    }
    if (cmd == QLatin1String("gifs.tip")) {
        // Live pass: the tile's tool tip as shown (a real QHelpEvent) and the footer while it is hovered.
        panel->hoverIndex(index);
        QWidget*     grid = panel->grid();
        const QPoint at   = grid->mapFrom(panel, panel->tileRect(index).center());
        QHelpEvent   help(QEvent::ToolTip, at, grid->mapToGlobal(at));
        QCoreApplication::sendEvent(grid, &help);
        return QString::fromLatin1("tip %1: shown %2 \"%3\"; plain \"%4\"; footer \"%5\" / \"%6\"")
            .arg(index)
            .arg(QToolTip::isVisible() ? 1 : 0)
            .arg(QToolTip::text().replace(QLatin1Char('\n'), QString::fromLatin1("\\n")), panel->toolTipFor(index).replace(QLatin1Char('\n'), QString::fromLatin1("\\n")),
                 panel->footerTitle(), panel->footerTextLines().join(QString::fromLatin1("\" + \"")));
    }
    if (cmd == QLatin1String("gifs.menu")) {
        // Live pass: the options menu, as the more button opens it (a tile's menu: gifs.click with button right).
        panel->openMenu(panel->mapToGlobal(QPoint(panel->width() / 2, 40)), QString());
        QWidget* popup = QApplication::activePopupWidget();
        return QString::fromLatin1("menu: popup %1").arg(popup ? popup->objectName() : QString::fromLatin1("none"));
    }
    if (cmd == QLatin1String("gifs.scroll")) {
        panel->scrollTo(c.value(QString::fromLatin1("y")).toInt(0));
        return QString::fromLatin1("scroll %1").arg(c.value(QString::fromLatin1("y")).toInt(0));
    }
    if (cmd == QLatin1String("gifs.hover")) {
        panel->hoverIndex(index);
        return QString::fromLatin1("hover %1: animation jobs %2, players %3, animating %4").arg(index).arg(lib->animationJobs()).arg(panel->playersCreated()).arg(panel->animating() ? 1 : 0);
    }
    if (cmd == QLatin1String("gifs.focus")) {
        panel->focusGrid();
        QKeyEvent home(QEvent::KeyPress, Qt::Key_Home, Qt::NoModifier);
        QCoreApplication::sendEvent(panel->grid(), &home);
        for (int i = 0; i < index; ++i) {
            QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
            QCoreApplication::sendEvent(panel->grid(), &right);
        }
        return QString::fromLatin1("focus %1: animation jobs %2, players %3").arg(index).arg(lib->animationJobs()).arg(panel->playersCreated());
    }
    if (cmd == QLatin1String("gifs.send")) {
        const bool ok = panel->sendIndex(index, c.value(QString::fromLatin1("shift")).toInt() != 0);
        return QString::fromLatin1("send %1: %2, footer \"%3\"").arg(index).arg(ok ? QString::fromLatin1("sent") : QString::fromLatin1("not sent"), panel->footerText());
    }
    if (cmd == QLatin1String("gifs.remove")) {
        panel->removeIndex(index);
        return QString::fromLatin1("remove %1: list %2").arg(index).arg(lib->count());
    }
    if (cmd == QLatin1String("gifs.clear")) {
        panel->showConfirm();
        panel->confirmRemoveAll();
        return QString::fromLatin1("clear: list %1").arg(lib->count());
    }
    return QString::fromLatin1("unknown command ") + cmd;
}

// 2.3 live music: music.state, music.volume, music.devices (selftestmusic.cpp).
bool selfTestMusic(const QString& cmd, const QJsonObject& c, quint64 sch, QObject* owner, const std::function<void(const QString&)>& say);
// 2.7 Part B: contacts.mark, contacts.state, chat.colors, reply.bar (selftestv27b.cpp).
bool selfTestV27b(const QString& cmd, const QJsonObject& c, ChatIntegration* chat, const std::function<void(const QString&)>& say);
bool selfTestCustomDevicesOn(); // live pass B: music.devices is on (selftestmusic.cpp)
// 2.7 F1: input.set/state/menu, menu.dump/trigger, chat.spoilers, spoiler.click (selftestformat.cpp).
bool selfTestFormat(const QString& cmd, const QJsonObject& c, ChatTextSpoilers* spoilers, InputFormat* format, QTextBrowser* chat,
                    const QList<QPointer<QWidget>>& inputs, const std::function<void(const QString&)>& say);
// 2.7 dark mode: dark.on, dark.off, dark.toggle, dark.state, dark.metrics, dark.tip (selftestdark.cpp).
bool selfTestDark(const QString& cmd, const QJsonObject& c, const std::function<void(const QString&)>& say);

namespace {

// 2.2 emoji: a command's reaction as an emoji id. "emoji" is the emoji's text or wire code ("1f525");
// otherwise "reaction" is a v1 index (0 thumbs up .. 5 fire), as the part-2 scripts were written.
int reactionOf(const QJsonObject& c)
{
    const QString text = c.value(QString::fromLatin1("emoji")).toString();
    if (!text.isEmpty()) {
        const int byText = emoji::find(text);
        return byText >= 0 ? byText : emoji::fromWireCode(text.toLatin1());
    }
    return proto::legacyReactionEmoji(c.value(QString::fromLatin1("reaction")).toInt(0));
}

QString reactionName(int reaction)
{
    const int legacy = proto::legacyReactionIndex(reaction);
    const QString code = QString::fromLatin1(emoji::wireCode(reaction));
    return legacy >= 0 ? QString::fromLatin1("%1/%2").arg(legacy).arg(code) : code;
}

QString stateName(UploadState s)
{
    switch (s) {
    case UploadState::Preparing: return QString::fromLatin1("Preparing");
    case UploadState::Compressing: return QString::fromLatin1("Compressing");
    case UploadState::Uploading: return QString::fromLatin1("Uploading");
    case UploadState::Posting: return QString::fromLatin1("Posting");
    case UploadState::Done: return QString::fromLatin1("Done");
    case UploadState::Failed: return QString::fromLatin1("Failed");
    case UploadState::Canceled: return QString::fromLatin1("Canceled");
    }
    return QString::fromLatin1("?");
}

QString mediaStateName(MediaState s)
{
    switch (s) {
    case MediaState::Idle: return QString::fromLatin1("Idle");
    case MediaState::Queued: return QString::fromLatin1("Queued");
    case MediaState::Downloading: return QString::fromLatin1("Downloading");
    case MediaState::Ready: return QString::fromLatin1("Ready");
    case MediaState::Failed: return QString::fromLatin1("Failed");
    }
    return QString::fromLatin1("?");
}

QStringList stringList(const QJsonValue& v)
{
    QStringList out;
    if (v.isString())
        out << v.toString();
    for (const QJsonValue& item : v.toArray())
        out << item.toString();
    return out;
}

SendQuality qualityOf(const QString& q)
{
    if (q == QLatin1String("original"))
        return SendQuality::Original;
    if (q == QLatin1String("1080"))
        return SendQuality::P1080;
    if (q == QLatin1String("720"))
        return SendQuality::P720;
    if (q == QLatin1String("480"))
        return SendQuality::P480;
    return SendQuality::Auto;
}

QWidget* topLevelNamed(const QString& name)
{
    for (QWidget* w : QApplication::topLevelWidgets()) {
        if (w->objectName() == name && w->isVisible())
            return w;
    }
    return nullptr;
}

QString describeWidgetTexts(QWidget* root)
{
    QStringList parts;
    for (QLabel* label : root->findChildren<QLabel*>()) {
        if (label->isVisible() && !label->text().trimmed().isEmpty())
            parts << QString::fromLatin1("label{") + label->text().simplified() + QLatin1Char('}');
    }
    for (QAbstractButton* button : root->findChildren<QAbstractButton*>()) {
        if (button->isVisible() && !button->text().isEmpty())
            parts << QString::fromLatin1("button{%1%2%3}")
                         .arg(button->text(), button->isEnabled() ? QString() : QString::fromLatin1(" disabled"),
                              button->isCheckable() ? (button->isChecked() ? QString::fromLatin1(" on") : QString::fromLatin1(" off")) : QString());
    }
    return parts.join(QLatin1Char(' '));
}

} // namespace

SelfTest::SelfTest(Core* core, ChatIntegration* chat, Hooks hooks, QObject* parent)
    : QObject(parent)
    , m_core(core)
    , m_chat(chat)
    , m_hooks(std::move(hooks))
{
    m_poll = new QTimer(this);
    m_poll->setInterval(1000);
    connect(m_poll, &QTimer::timeout, this, &SelfTest::poll);
    m_poll->start();
    m_step = new QTimer(this);
    m_step->setSingleShot(true);
    connect(m_step, &QTimer::timeout, this, &SelfTest::runOne);
}

void SelfTest::poll()
{
    if (m_running)
        return;
    const QString path = ts3::dataDir() + QString::fromLatin1("/selftest_script.txt");
    if (!QFile::exists(path))
        return;
    if (!isLocal(ts3::currentConnection()))
        return; // waits (the file stays) until the current tab is a localhost server
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QString text = QString::fromUtf8(file.readAll());
    file.close();
    file.remove();
    m_lines.clear();
    for (const QString& line : text.split(QRegularExpression(QString::fromLatin1("[\r\n]+")), Qt::SkipEmptyParts)) {
        if (!line.trimmed().isEmpty() && !line.trimmed().startsWith(QLatin1Char('#')))
            m_lines << line.trimmed();
    }
    m_pos     = 0;
    m_running = true;
    say(QString::fromLatin1("start (%1 commands)").arg(m_lines.size()));
    next(0);
}

void SelfTest::next(int delayMs)
{
    m_step->start(qMax(0, delayMs));
}

void SelfTest::finish(const QString& why)
{
    m_running = false;
    m_lines.clear();
    say(QString::fromLatin1("end (") + why + QLatin1Char(')'));
}

void SelfTest::runOne()
{
    if (!m_running)
        return;
    if (m_pos >= m_lines.size()) {
        finish(QString::fromLatin1("done"));
        return;
    }
    if (!isLocal(ts3::currentConnection())) {
        // A tab that is still connecting (e.g. right after "connect") gets 20 s.
        if (m_notLocalSince == 0)
            m_notLocalSince = QDateTime::currentMSecsSinceEpoch();
        if (QDateTime::currentMSecsSinceEpoch() - m_notLocalSince < 20000) {
            next(500);
            return;
        }
        finish(QString::fromLatin1("stopped: the current tab is not a localhost server"));
        return;
    }
    m_notLocalSince = 0;
    const QString       line = m_lines.at(m_pos++);
    QJsonParseError     error;
    const QJsonDocument doc = QJsonDocument::fromJson(line.toUtf8(), &error);
    if (!doc.isObject()) {
        say(QString::fromLatin1("bad line %1: %2").arg(m_pos).arg(error.errorString()));
        next(0);
        return;
    }
    say(QString::fromLatin1("> ") + selftest::echoLine(line).left(400)); // 2.6: a password shows as *** (S18)
    if (run(doc.object()))
        next(0);
}

QString SelfTest::findKey(const QString& namePart) const
{
    const QStringList keys = m_core->keys();
    for (int i = keys.size() - 1; i >= 0; --i) {
        const MediaEntry* e = m_core->entry(keys.at(i));
        if (e && e->link.fileName.contains(namePart, Qt::CaseInsensitive))
            return keys.at(i);
    }
    return QString();
}

QString SelfTest::saveGrab(QWidget* widget, const QString& name) const
{
    if (!widget)
        return QString();
    const QString dir = ts3::dataDir() + QString::fromLatin1("/debug");
    QDir().mkpath(dir);
    QString safe = name;
    safe.replace(QRegularExpression(QString::fromLatin1("[^A-Za-z0-9_.-]")), QString::fromLatin1("_"));
    const QString path = dir + QLatin1Char('/') + safe + QString::fromLatin1(".png");
    widget->grab().save(path);
    return path;
}

void SelfTest::logJobs() const
{
    for (int id : m_core->uploadIds()) {
        const UploadJob* j = m_core->upload(id);
        if (!j)
            continue;
        say(QString::fromLatin1("job %1 batch %2 %3%4 %5 -> %6 size %7 album %8 spoiler %9 compression %10 \"%11\"")
                .arg(QString::number(j->id), QString::number(j->batch), stateName(j->state), j->waiting ? QString::fromLatin1(" (waiting)") : QString(),
                     QFileInfo(j->sourcePath).fileName(), j->remoteDir + QLatin1Char('/') + j->remoteName, QString::number(j->size),
                     QString::number(j->inAlbum ? 1 : 0), QString::number(j->spoiler ? 1 : 0))
                .arg(static_cast<int>(j->compression))
                .arg(j->message.left(300)));
    }
}

void SelfTest::logEntries(const QString& match) const
{
    for (const QString& key : m_core->keys()) {
        const MediaEntry* e = m_core->entry(key);
        if (!e || (!match.isEmpty() && !e->link.fileName.contains(match, Qt::CaseInsensitive)))
            continue;
        say(QString::fromLatin1("entry %1 kind %2 state %3 err %4 own %5 sha %6 verified %7 received %8 sp %9 hidden %10 album %11/%12 preview %13 \"%14\"")
                .arg(e->link.fileName, QString::number(static_cast<int>(e->kind)), mediaStateName(e->state), QString::number(static_cast<int>(e->error)),
                     QString::number(e->isOwnUpload ? 1 : 0), QString::fromLatin1(e->link.sha256.toHex().left(16)), QString::number(e->check.verified ? 1 : 0),
                     QString::fromLatin1(e->check.received.toHex().left(16)), QString::number(e->link.spoiler ? 1 : 0))
                .arg(m_core->isSpoilerHidden(key) ? 1 : 0)
                .arg(e->link.albumIndex)
                .arg(e->link.albumCount)
                .arg(mediaStateName(e->previewState))
                .arg(e->errorText.left(200))
            + (e->link.serverUid == QLatin1String("tsmedia-web") ? QString::fromLatin1(" [from a website]") // 2.4 live pass A
                                                                 : QString::fromLatin1(" [TeamSpeak server, channel %1, %2]").arg(e->link.channelId).arg(e->link.remoteFile())));
    }
}

void SelfTest::waitIdle(qint64 deadline)
{
    bool busy = false;
    for (int id : m_core->uploadIds()) {
        const UploadJob* j = m_core->upload(id);
        if (j && (j->state == UploadState::Preparing || j->state == UploadState::Compressing || j->state == UploadState::Uploading || j->state == UploadState::Posting))
            busy = true;
    }
    if (busy && QDateTime::currentMSecsSinceEpoch() < deadline) {
        if (m_logJobsEveryMs > 0 && QDateTime::currentMSecsSinceEpoch() - m_jobsLoggedAt >= m_logJobsEveryMs) {
            m_jobsLoggedAt = QDateTime::currentMSecsSinceEpoch();
            for (int id : m_core->uploadIds()) {
                const UploadJob* j = m_core->upload(id);
                if (j && j->state != UploadState::Done && j->state != UploadState::Failed && j->state != UploadState::Canceled)
                    say(QString::fromLatin1("progress job %1 %2%3 %4% label %5 encoder %6 finishing %7 size %8/%9 \"%10\"")
                            .arg(QString::number(j->id), stateName(j->state), j->waiting ? QString::fromLatin1(" (waiting)") : QString(),
                                 QString::number(qRound(j->progress * 100)), j->compressLabel, QString::number(j->compressEncoder),
                                 QString::number(j->compressFinishing ? 1 : 0), QString::number(j->size), QString::number(j->originalSize))
                            .arg(j->message.left(160)));
            }
        }
        auto*              t = new QTimer(this);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, this, [this, t, deadline] {
            t->deleteLater();
            waitIdle(deadline);
        });
        t->start(500);
        return;
    }
    m_logJobsEveryMs = 0;
    say(busy ? QString::fromLatin1("waitidle: timed out") : QString::fromLatin1("waitidle: idle"));
    logJobs();
    next(0);
}

void SelfTest::waitCompose(qint64 deadline)
{
    auto* dialog = qobject_cast<ComposeDialog*>(topLevelNamed(QString::fromLatin1("tsmediaCompose")));
    if (dialog && dialog->isBusy() && QDateTime::currentMSecsSinceEpoch() < deadline) {
        auto* t = new QTimer(this);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, this, [this, t, deadline] {
            t->deleteLater();
            waitCompose(deadline);
        });
        t->start(300);
        return;
    }
    say(dialog ? (dialog->isBusy() ? QString::fromLatin1("compose.wait: still busy") : QString::fromLatin1("compose.wait: ready")) : QString::fromLatin1("compose.wait: no send window"));
    next(0);
}

namespace {

// 2.7 F3: the Settings window's sidebar and pages, and a standard button of either of its two button boxes.
QListWidget* settingsNav(QWidget* dialog)
{
    return dialog ? dialog->findChild<QListWidget*>(QString::fromLatin1("tsmediaSettingsNav")) : nullptr;
}

QPushButton* settingsButton(QWidget* dialog, QDialogButtonBox::StandardButton which)
{
    if (!dialog)
        return nullptr;
    for (QDialogButtonBox* box : dialog->findChildren<QDialogButtonBox*>()) {
        if (QPushButton* b = box->button(which))
            return b;
    }
    return nullptr;
}

// 2.7.3 (M2): the Settings window's controls of a type on every page (a page isn't in the window until first shown).
template <class T>
QList<T*> settingsControls(QWidget* dialog)
{
    if (auto* settings = qobject_cast<SettingsDialog*>(dialog))
        return settings->controls<T>();
    return dialog->findChildren<T*>();
}

// The page holding w becomes the current one (so a grab shows it).
void showSettingsPageOf(QWidget* dialog, QWidget* w)
{
    if (auto* settings = qobject_cast<SettingsDialog*>(dialog)) {
        settings->showTabOf(w); // 2.7.3 (M2): also a page not shown yet
        return;
    }
    QListWidget* nav   = settingsNav(dialog);
    auto*        stack = dialog ? dialog->findChild<QStackedWidget*>(QString::fromLatin1("tsmediaSettingsPages")) : nullptr;
    if (!nav || !stack || !w)
        return;
    for (int i = 0; i < stack->count(); ++i) {
        if (stack->widget(i)->isAncestorOf(w)) {
            nav->setCurrentRow(i);
            return;
        }
    }
}

// Closes Settings as its Cancel button does (2.7: Esc and the window's X ask about unsaved changes first).
void closeSettings(QWidget* dialog)
{
    if (QPushButton* cancel = settingsButton(dialog, QDialogButtonBox::Cancel))
        cancel->click();
    else if (auto* d = qobject_cast<QDialog*>(dialog))
        d->reject();
    else if (dialog)
        dialog->close();
}

} // namespace

// Opens Settings (tab < 0), then grabs page after page of the sidebar (2.7), then closes it.
void SelfTest::settingsStep(const QString& prefix, int tab)
{
    QWidget* dialog = m_hooks.settingsDialog ? m_hooks.settingsDialog() : nullptr;
    if (tab < 0) {
        if (!dialog && m_hooks.openSettings)
            m_hooks.openSettings();
        auto* t = new QTimer(this);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, this, [this, t, prefix] {
            t->deleteLater();
            settingsStep(prefix, 0);
        });
        t->start(1200);
        return;
    }
    QListWidget* nav = settingsNav(dialog);
    if (!dialog || !nav) {
        say(QString::fromLatin1("settings.grab: no settings dialog"));
        next(0);
        return;
    }
    if (tab > 0) { // the page chosen in the previous step has been painted by now
        const int     shown = tab - 1;
        const QString path  = saveGrab(dialog, QString::fromLatin1("%1_%2_%3").arg(prefix).arg(shown).arg(nav->item(shown)->text()));
        say(QString::fromLatin1("settings.grab: page %1 \"%2\" %3x%4 -> %5").arg(shown).arg(nav->item(shown)->text()).arg(dialog->width()).arg(dialog->height()).arg(path));
    }
    int page = tab;
    while (page < nav->count() && nav->isRowHidden(page))
        ++page; // pages without content aren't in the sidebar
    if (page >= nav->count()) {
        say(QString::fromLatin1("settings.grab: %1 pages; dialog \"%2\"").arg(nav->count()).arg(dialog->windowTitle()));
        closeSettings(dialog);
        next(500);
        return;
    }
    nav->setCurrentRow(page);
    auto* t = new QTimer(this);
    t->setSingleShot(true);
    connect(t, &QTimer::timeout, this, [this, t, prefix, page] {
        t->deleteLater();
        settingsStep(prefix, page + 1);
    });
    t->start(500);
}

bool SelfTest::run(const QJsonObject& c)
{
    const QString cmd = c.value(QString::fromLatin1("cmd")).toString();
    const uint64  sch = ts3::currentConnection();

    if (cmd == QLatin1String("wait")) {
        next(c.value(QString::fromLatin1("ms")).toInt(1000));
        return false;
    }
    if (cmd == QLatin1String("log")) {
        say(QString::fromLatin1("marker ") + c.value(QString::fromLatin1("text")).toString());
        return true;
    }
    if (!m_chat) {
        say(QString::fromLatin1("no chat integration"));
        return true;
    }
    // 2.5 zoom: {"cmd":"chat.zoom","steps":3} (or -3). 2.7 (design L8): the saved zoom by steps of 1 pt through
    // ChatIntegration::setChatZoom (the Settings row's path: every chat, saved); a zoomIn here would read as TeamSpeak's
    // new chat font. The wheel's own path is chat.wheel. The [scale] line follows once it settles.
    if (cmd == QLatin1String("chat.zoom")) {
        QTextBrowser* b = m_chat->visibleChatBrowser();
        if (!b) {
            say(QString::fromLatin1("chat.zoom: no visible chat"));
            return true;
        }
        const int steps = c.value(QString::fromLatin1("steps")).toInt(1);
        if (steps != 0)
            m_chat->setChatZoom(m_chat->chatZoom() + Settings::chatZoomStep * steps);
        const PreviewScale now    = m_chat->scaleOf(b);
        const ChatScale*   scaler = m_chat->chatScale(b);
        say(QString::fromLatin1("chat.zoom %1: font %2 pt, the applied scale before the pass s %3 c %4 R %5; passes %6 holds %7 pending %8; "
                                "pictures %9 MiB in %10 booked, budget scans %11")
                .arg(steps)
                .arg(b->font().pointSizeF())
                .arg(now.s(), 0, 'f', 2)
                .arg(now.c(), 0, 'f', 2)
                .arg(now.ratio(), 0, 'f', 2)
                .arg(scaler ? scaler->passes() : -1)
                .arg(scaler ? scaler->holds() : -1)
                .arg(scaler && scaler->pending() ? 1 : 0)
                .arg(scaler ? static_cast<double>(scaler->pictureBytes()) / (1024.0 * 1024.0) : -1.0, 0, 'f', 1)
                .arg(scaler ? scaler->pictureCount() : -1)
                .arg(scaler ? scaler->budgetScans() : -1));
        return true;
    }
    // 2.5 zoom live pass: a Ctrl + mouse wheel gesture as Qt delivers it: a QWheelEvent with Ctrl on the chat's
    // viewport (through every event filter there, then QTextEdit::wheelEvent), one notch every ms.
    // {"cmd":"chat.wheel","steps":3,"ms":40} (negative steps zoom out; "delta" 120 per notch, less for a touchpad).
    if (cmd == QLatin1String("chat.wheel")) {
        QTextBrowser* b = m_chat->visibleChatBrowser();
        if (!b) {
            say(QString::fromLatin1("chat.wheel: no visible chat"));
            return true;
        }
        const int                    steps  = c.value(QString::fromLatin1("steps")).toInt(1);
        const int                    ms     = qMax(0, c.value(QString::fromLatin1("ms")).toInt(40));
        const int                    delta  = c.value(QString::fromLatin1("delta")).toInt(120) * (steps < 0 ? -1 : 1);
        const qreal                  before = b->font().pointSizeF();
        const QPointer<QTextBrowser> guard(b);
        for (int i = 0; i < qAbs(steps); ++i) {
            later(i * ms, [guard, delta] {
                if (!guard)
                    return;
                QWidget*      vp = guard->viewport();
                const QPointF pos(vp->width() / 2.0, vp->height() / 2.0);
                QWheelEvent   e(pos, QPointF(vp->mapToGlobal(pos.toPoint())), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
                QApplication::sendEvent(vp, &e);
            });
        }
        later(qAbs(steps) * ms, [this, guard, steps, before] {
            say(QString::fromLatin1("chat.wheel %1: font %2 -> %3 pt").arg(steps).arg(before).arg(guard ? guard->font().pointSizeF() : -1.0));
            next(0);
        });
        return false;
    }
    if (cmd == QLatin1String("upload")) {
        m_core->uploadFiles(stringList(c.value(QString::fromLatin1("files"))), m_chat->currentTarget());
        return true;
    }
    if (cmd == QLatin1String("send")) {
        SendRequest request;
        request.target  = m_chat->currentTarget();
        request.caption = c.value(QString::fromLatin1("caption")).toString();
        request.album   = c.value(QString::fromLatin1("album")).toBool(false);
        QSet<int> spoilers;
        for (const QJsonValue& v : c.value(QString::fromLatin1("spoiler")).toArray())
            spoilers.insert(v.toInt());
        const SendQuality quality = qualityOf(c.value(QString::fromLatin1("quality")).toString());
        const QStringList files   = stringList(c.value(QString::fromLatin1("files")));
        for (int i = 0; i < files.size(); ++i) {
            SendItem item;
            item.path    = files.at(i);
            item.spoiler = spoilers.contains(i);
            item.quality = quality;
            request.items.append(item);
        }
        const int repeat = qMax(1, c.value(QString::fromLatin1("repeat")).toInt(1));
        for (int r = 0; r < repeat; ++r) {
            SendRequest copy = request;
            if (repeat > 1 && !copy.caption.isEmpty())
                copy.caption += QString::fromLatin1(" #%1").arg(r + 1);
            const int batch = m_core->send(copy);
            say(QString::fromLatin1("send: batch %1 (%2 items, caption %3 chars, album %4)").arg(batch).arg(copy.items.size()).arg(copy.caption.size()).arg(copy.album ? 1 : 0));
        }
        return true;
    }
    if (cmd == QLatin1String("compose")) {
        QWidget* source = m_chat->visibleChatBrowser();
        for (const auto& input : m_chat->m_inputs) {
            if (input && input->isVisible()) {
                source = input;
                break;
            }
        }
        m_chat->openCompose(source, stringList(c.value(QString::fromLatin1("files"))), QImage(), m_chat->currentTarget(), c.value(QString::fromLatin1("caption")).toString());
        say(QString::fromLatin1("compose: open %1").arg(topLevelNamed(QString::fromLatin1("tsmediaCompose")) ? 1 : 0));
        return true;
    }
    if (cmd.startsWith(QLatin1String("compose."))) {
        auto* dialog = qobject_cast<ComposeDialog*>(topLevelNamed(QString::fromLatin1("tsmediaCompose")));
        if (!dialog) {
            say(cmd + QString::fromLatin1(": no send window"));
            return true;
        }
        if (cmd == QLatin1String("compose.set")) {
            if (c.contains(QString::fromLatin1("caption"))) {
                QLineEdit* field = dialog->captionField();
                field->setFocus();
                field->selectAll();
                field->insert(c.value(QString::fromLatin1("caption")).toString()); // as if typed: textEdited fires
            }
            if (c.contains(QString::fromLatin1("album")))
                dialog->setAlbum(c.value(QString::fromLatin1("album")).toBool());
            for (const QJsonValue& v : c.value(QString::fromLatin1("spoiler")).toArray())
                dialog->setSpoiler(v.toInt(), true);
            for (const QJsonValue& v : c.value(QString::fromLatin1("quality")).toArray())
                dialog->setQualityIndex(v.toArray().at(0).toInt(), v.toArray().at(1).toInt());
            say(QString::fromLatin1("compose.set: %1 items").arg(dialog->itemCount()));
            return true;
        }
        if (cmd == QLatin1String("compose.wait")) {
            waitCompose(QDateTime::currentMSecsSinceEpoch() + c.value(QString::fromLatin1("timeout")).toInt(20000));
            return false;
        }
        if (cmd == QLatin1String("compose.grab")) {
            say(QString::fromLatin1("compose.grab: %1x%2 -> %3").arg(dialog->width()).arg(dialog->height()).arg(saveGrab(dialog, c.value(QString::fromLatin1("name")).toString())));
            return true;
        }
        if (cmd == QLatin1String("compose.log")) {
            say(QString::fromLatin1("compose.log: \"%1\" items %2 caption \"%3\" %4")
                    .arg(dialog->windowTitle(), QString::number(dialog->itemCount()), dialog->captionField()->text(), describeWidgetTexts(dialog)));
            for (int i = 0; i < dialog->itemCount(); ++i) {
                QStringList q;
                for (const videocompress::Choice& choice : dialog->qualityChoices(i))
                    q << choice.label;
                say(QString::fromLatin1("compose.item %1: %2 quality [%3]").arg(i).arg(QFileInfo(dialog->itemAt(i).path).fileName(), q.join(QString::fromLatin1(", "))));
            }
            return true;
        }
        if (cmd == QLatin1String("compose.send")) {
            auto* box = dialog->findChild<QDialogButtonBox*>();
            for (QAbstractButton* b : box ? box->buttons() : QList<QAbstractButton*>()) {
                if (box->buttonRole(b) == QDialogButtonBox::AcceptRole) {
                    say(QString::fromLatin1("compose.send: \"%1\" enabled %2").arg(b->text()).arg(b->isEnabled() ? 1 : 0));
                    if (b->isEnabled())
                        b->click();
                    return true;
                }
            }
            say(QString::fromLatin1("compose.send: no Send button"));
            return true;
        }
        if (cmd == QLatin1String("compose.cancel")) {
            dialog->reject();
            return true;
        }
    }
    if (cmd == QLatin1String("settings.open")) {
        if (m_hooks.openSettings)
            m_hooks.openSettings();
        return true;
    }
    if (cmd == QLatin1String("settings.grab")) {
        settingsStep(c.value(QString::fromLatin1("prefix")).toString(QString::fromLatin1("settings")), -1);
        return false;
    }
    if (cmd == QLatin1String("snap")) {
        const QString name = c.value(QString::fromLatin1("name")).toString(QString::fromLatin1("snap"));
        if (c.value(QString::fromLatin1("all")).toBool()) {
            int n = 0;
            for (auto it = m_chat->m_views.begin(); it != m_chat->m_views.end(); ++it) {
                QTextBrowser* b = it->browser;
                if (!b)
                    continue;
                say(QString::fromLatin1("snap: view %1 visible %2 %3x%4 blocks %5 -> %6")
                        .arg(n)
                        .arg(b->isVisible() ? 1 : 0)
                        .arg(b->width())
                        .arg(b->height())
                        .arg(b->document()->blockCount())
                        .arg(saveGrab(b, QString::fromLatin1("%1_%2").arg(name).arg(n))));
                ++n;
            }
        } else {
            QTextBrowser* b = m_chat->visibleChatBrowser();
            say(QString::fromLatin1("snap: %1").arg(b ? saveGrab(b, name) : QString::fromLatin1("no visible chat")));
        }
        return true;
    }
    if (cmd == QLatin1String("tab")) { // a chat tab or a server tab of the main window, by its text
        const QString name  = c.value(QString::fromLatin1("name")).toString();
        bool          found = false;
        const int index = c.value(QString::fromLatin1("index")).toInt(0); // the n-th match (server tabs share names)
        int       seen  = 0;
        if (QWidget* mw = m_chat->mainWindow()) {
            const bool serverTabs = c.value(QString::fromLatin1("server")).toBool(false); // only the server tab bar
            const bool chatTabs   = c.value(QString::fromLatin1("chat")).toBool(false);   // only the chat tab bar (part 5)
            for (QTabBar* bar : mw->findChildren<QTabBar*>()) {
                if (!bar->isVisible())
                    continue; // a hidden server tab's chat tabs
                if (serverTabs && bar->objectName() == QLatin1String("ChatTabBar"))
                    continue;
                if (chatTabs && bar->objectName() != QLatin1String("ChatTabBar"))
                    continue;
                // 2.7.1: {"cmd":"tab","server":true,"name":...,"at":N}: the N-th tab of the bar that has one named so
                bool named = false;
                for (int i = 0; i < bar->count(); ++i)
                    named = named || bar->tabText(i).contains(name, Qt::CaseInsensitive);
                if (serverTabs && c.contains(QString::fromLatin1("at")) && named && !found) {
                    const int at = c.value(QString::fromLatin1("at")).toInt();
                    if (at >= 0 && at < bar->count()) {
                        bar->setCurrentIndex(at);
                        found = true;
                        say(QString::fromLatin1("tab: %1 #%2 \"%3\" selected").arg(bar->objectName()).arg(at).arg(bar->tabText(at)));
                    }
                }
                for (int i = 0; i < bar->count() && !found; ++i) {
                    if (bar->tabText(i).contains(name, Qt::CaseInsensitive) && seen++ < index)
                        continue;
                    if (bar->tabText(i).contains(name, Qt::CaseInsensitive)) {
                        bar->setCurrentIndex(i);
                        found = true;
                        say(QString::fromLatin1("tab: %1 \"%2\" selected").arg(bar->objectName(), bar->tabText(i)));
                    }
                }
            }
        }
        if (!found)
            say(QString::fromLatin1("tab: none named ") + name);
        next(600);
        return false;
    }
    if (cmd == QLatin1String("style")) { // test builds: a TeamSpeak skin's style sheet for this session
        static QString saved;               // Qt-allocated text (read from TeamSpeak), never a literal
        static bool    swapped = false;
        if (c.value(QString::fromLatin1("restore")).toBool()) {
            if (swapped) {
                qApp->setStyleSheet(saved);
                swapped = false;
                saved   = QString();
            }
            say(QString::fromLatin1("style: restored"));
        } else {
            QFile file(c.value(QString::fromLatin1("file")).toString());
            if (file.open(QIODevice::ReadOnly)) {
                if (!swapped) {
                    saved   = qApp->styleSheet();
                    swapped = true;
                }
                qApp->setStyleSheet(QString::fromUtf8(file.readAll()));
                say(QString::fromLatin1("style: %1 applied (TeamSpeak's own: %2 chars, main window %3 chars)").arg(file.fileName()).arg(saved.size()).arg(m_chat->mainWindow() ? m_chat->mainWindow()->styleSheet().size() : -1));
            } else {
                say(QString::fromLatin1("style: can't read ") + file.fileName());
            }
        }
        next(800);
        return false;
    }
    if (cmd == QLatin1String("snapkey")) { // scrolls the visible chat to a file's preview, then grabs it
        QTextBrowser* b    = m_chat->visibleChatBrowser();
        const QString key  = findKey(c.value(QString::fromLatin1("name")).toString());
        const QString out  = c.value(QString::fromLatin1("out")).toString(QString::fromLatin1("snapkey"));
        auto*         view = b ? m_chat->viewFor(b) : nullptr;
        if (!view || key.isEmpty()) {
            say(QString::fromLatin1("snapkey: no chat or no entry for ") + c.value(QString::fromLatin1("name")).toString());
            return true;
        }
        m_chat->ensurePositions(*view);
        int position = view->positionsByKey.value(key).isEmpty() ? -1 : view->positionsByKey.value(key).first();
        if (position < 0) {
            for (const QString& album : view->albumsByKey.value(key)) {
                for (const auto& pp : qAsConst(view->previews)) {
                    if (pp.key == album) {
                        position = pp.position;
                        break;
                    }
                }
                if (position >= 0)
                    break;
            }
        }
        if (position < 0) {
            say(QString::fromLatin1("snapkey: %1 has no preview in the visible chat").arg(m_core->entry(key)->link.fileName));
            return true;
        }
        const QTextBlock block = b->document()->findBlock(position);
        const QRectF     rect  = b->document()->documentLayout()->blockBoundingRect(block);
        b->verticalScrollBar()->setValue(qMax(0, static_cast<int>(rect.top()) - 30));
        QPointer<QTextBrowser> guard(b);
        auto*                  t = new QTimer(this);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, this, [this, t, guard, out] {
            t->deleteLater();
            say(QString::fromLatin1("snapkey: %1").arg(guard ? saveGrab(guard.data(), out) : QString::fromLatin1("chat gone")));
            if (guard)
                guard->verticalScrollBar()->setValue(guard->verticalScrollBar()->maximum());
            next(0);
        });
        t->start(900);
        return false;
    }
    if (cmd == QLatin1String("grabmain")) {
        say(QString::fromLatin1("grabmain: %1").arg(saveGrab(m_chat->mainWindow(), c.value(QString::fromLatin1("name")).toString(QString::fromLatin1("main")))));
        return true;
    }
    if (cmd == QLatin1String("jobs")) {
        logJobs();
        return true;
    }
    if (cmd == QLatin1String("entries")) {
        logEntries(c.value(QString::fromLatin1("match")).toString());
        return true;
    }
    if (cmd == QLatin1String("waitidle")) {
        m_logJobsEveryMs = c.value(QString::fromLatin1("logEvery")).toInt(0); // progress lines meanwhile
        m_jobsLoggedAt   = 0;
        waitIdle(QDateTime::currentMSecsSinceEpoch() + c.value(QString::fromLatin1("timeout")).toInt(120000));
        return false;
    }
    if (cmd == QLatin1String("reveal") || cmd == QLatin1String("play") || cmd == QLatin1String("download") || cmd == QLatin1String("viewer")) {
        const QString key = findKey(c.value(QString::fromLatin1("name")).toString());
        if (key.isEmpty()) {
            say(cmd + QString::fromLatin1(": no entry for ") + c.value(QString::fromLatin1("name")).toString());
            return true;
        }
        say(cmd + QString::fromLatin1(": ") + m_core->entry(key)->link.fileName);
        if (cmd == QLatin1String("reveal"))
            m_chat->revealSpoiler(key);
        else if (cmd == QLatin1String("play") && m_chat->media())
            m_chat->media()->click(key, VideoZone::Body, 0.0);
        else if (cmd == QLatin1String("download"))
            m_core->download(key, false);
        else if (cmd == QLatin1String("viewer"))
            m_chat->openViewer(key);
        return true;
    }
    if (cmd.startsWith(QLatin1String("viewer."))) {
        QWidget* viewer = topLevelNamed(QString::fromLatin1("tsmediaMediaViewer"));
        if (!viewer) {
            say(cmd + QString::fromLatin1(": no viewer"));
            return true;
        }
        if (cmd == QLatin1String("viewer.grab")) {
            say(QString::fromLatin1("viewer.grab: \"%1\" %2x%3 -> %4")
                    .arg(viewer->windowTitle())
                    .arg(viewer->width())
                    .arg(viewer->height())
                    .arg(saveGrab(viewer, c.value(QString::fromLatin1("name")).toString(QString::fromLatin1("viewer")))));
        } else if (cmd == QLatin1String("viewer.key")) {
            const QString name = c.value(QString::fromLatin1("key")).toString();
            int           key  = Qt::Key_Space;
            if (name == QLatin1String("Right"))
                key = Qt::Key_Right;
            else if (name == QLatin1String("Left"))
                key = Qt::Key_Left;
            else if (name == QLatin1String("Escape"))
                key = Qt::Key_Escape;
            else if (name == QLatin1String("Return"))
                key = Qt::Key_Return;
            QWidget*  target = QApplication::focusWidget() && QApplication::focusWidget()->window() == viewer ? QApplication::focusWidget() : viewer;
            QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
            QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier);
            QApplication::sendEvent(target, &press);
            QApplication::sendEvent(target, &release);
        } else if (cmd == QLatin1String("viewer.close")) {
            viewer->close();
        }
        return true;
    }
    if (cmd == QLatin1String("clearcache")) {
        m_core->clearCache();
        return true;
    }
    if (cmd == QLatin1String("faketailzero")) { // 2.3.2: as selftest_options.txt "fake_tail_zero=<n>"
        m_core->setFakeTailZero(c.value(QString::fromLatin1("n")).toInt(1));
        return true;
    }
    if (cmd == QLatin1String("cancel")) {
        for (int id : m_core->uploadIds()) {
            if (m_core->canCancelUpload(id))
                m_core->cancelUpload(id);
        }
        return true;
    }
    if (cmd == QLatin1String("sendoriginal")) {
        for (int id : m_core->uploadIds()) {
            if (m_core->canSendOriginal(id)) {
                say(QString::fromLatin1("sendoriginal: job %1").arg(id));
                m_core->sendOriginal(id);
            }
        }
        return true;
    }
    if (cmd == QLatin1String("dump")) {
        QFile file(ts3::dataDir() + QString::fromLatin1("/debug/widget_dump.txt"));
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            file.write(m_chat->dumpWidgetTree().toUtf8());
        say(QString::fromLatin1("dump: written"));
        return true;
    }
    if (cmd == QLatin1String("action")) { // triggers a main-window action by its text (queued), e.g. "Options"
        const QString text  = c.value(QString::fromLatin1("text")).toString();
        QAction*      found = nullptr;
        if (QWidget* mw = m_chat->mainWindow()) {
            for (QAction* a : mw->findChildren<QAction*>()) {
                QString t = a->text();
                t.remove(QLatin1Char('&'));
                if (t.compare(text, Qt::CaseInsensitive) == 0) {
                    found = a;
                    break;
                }
            }
        }
        say(QString::fromLatin1("action: %1").arg(found ? found->text() + QString::fromLatin1(" (") + found->shortcut().toString() + QLatin1Char(')') : QString::fromLatin1("not found")));
        if (found)
            QMetaObject::invokeMethod(found, "trigger", Qt::QueuedConnection);
        next(1500);
        return false;
    }
    if (cmd == QLatin1String("dumpui")) { // visible windows with the texts of their widgets
        QString out;
        std::function<void(QWidget*, int)> walk = [&](QWidget* w, int depth) {
            if (!w->isVisible())
                return;
            QString line = QString(depth * 2, QLatin1Char(' ')) + QString::fromLatin1(w->metaObject()->className());
            if (!w->objectName().isEmpty())
                line += QLatin1Char('#') + w->objectName();
            if (auto* b = qobject_cast<QAbstractButton*>(w))
                line += QString::fromLatin1(" text=\"%1\"%2").arg(b->text(), b->isCheckable() ? (b->isChecked() ? QString::fromLatin1(" [x]") : QString::fromLatin1(" [ ]")) : QString());
            else if (auto* l = qobject_cast<QLabel*>(w))
                line += QString::fromLatin1(" text=\"%1\"").arg(l->text().left(120));
            else if (auto* bar = qobject_cast<QTabBar*>(w)) {
                QStringList tabs;
                for (int i = 0; i < bar->count(); ++i)
                    tabs << bar->tabText(i);
                line += QString::fromLatin1(" tabs=") + tabs.join(QLatin1Char('|'));
            } else if (auto* view = qobject_cast<QAbstractItemView*>(w)) {
                QStringList rows;
                QAbstractItemModel* model = view->model();
                std::function<void(const QModelIndex&, int)> rowsOf = [&](const QModelIndex& parent, int level) {
                    for (int r = 0; model && r < model->rowCount(parent) && rows.size() < 80; ++r) {
                        const QModelIndex index = model->index(r, 0, parent);
                        QStringList cols;
                        for (int col = 0; col < model->columnCount(parent) && col < 4; ++col)
                            cols << model->index(r, col, parent).data().toString() + (model->index(r, col, parent).data(Qt::CheckStateRole).isValid() ? QString::fromLatin1("{check=%1}").arg(model->index(r, col, parent).data(Qt::CheckStateRole).toInt()) : QString());
                        rows << QString(level, QLatin1Char('>')) + cols.join(QLatin1Char('/'));
                        rowsOf(index, level + 1);
                    }
                };
                rowsOf(QModelIndex(), 0);
                line += QString::fromLatin1(" rows=[") + rows.join(QString::fromLatin1("; ")) + QLatin1Char(']');
            }
            out += line + QLatin1Char('\n');
            for (QObject* child : w->children()) {
                if (auto* cw = qobject_cast<QWidget*>(child)) {
                    if (!cw->isWindow())
                        walk(cw, depth + 1);
                }
            }
        };
        for (QWidget* top : QApplication::topLevelWidgets()) {
            if (top->isVisible() && top != m_chat->mainWindow())
                walk(top, 0);
        }
        QDir().mkpath(ts3::dataDir() + QString::fromLatin1("/debug"));
        QFile file(ts3::dataDir() + QString::fromLatin1("/debug/") + c.value(QString::fromLatin1("name")).toString(QString::fromLatin1("ui_dump")) + QString::fromLatin1(".txt"));
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            file.write(out.toUtf8());
        say(QString::fromLatin1("dumpui: %1 lines").arg(out.count(QLatin1Char('\n'))));
        return true;
    }
    // 2.5 zoom live pass: a font dialog TeamSpeak opened (Options > Chat > Change Font, QFontDialog::getFont): that
    // font at pt points (the family kept unless given), then OK. {"cmd":"fontdlg","pt":12}
    if (cmd == QLatin1String("fontdlg")) {
        QFontDialog* dialog = nullptr;
        for (QWidget* top : QApplication::topLevelWidgets()) {
            if (auto* d = qobject_cast<QFontDialog*>(top); d && d->isVisible())
                dialog = d;
        }
        if (!dialog) {
            say(QString::fromLatin1("fontdlg: no font dialog"));
            return true;
        }
        QFont font = dialog->currentFont();
        const QString before = font.toString();
        if (c.contains(QString::fromLatin1("family")))
            font.setFamily(c.value(QString::fromLatin1("family")).toString());
        if (c.contains(QString::fromLatin1("pt")))
            font.setPointSizeF(c.value(QString::fromLatin1("pt")).toDouble());
        dialog->setCurrentFont(font);
        say(QString::fromLatin1("fontdlg: \"%1\" -> \"%2\", OK").arg(before, dialog->currentFont().toString()));
        QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection); // getFont's own loop ends from the event loop
        next(1200);
        return false;
    }
    if (cmd == QLatin1String("click")) {
        // A button of a visible TeamSpeak window (e.g. Options > Addons > "Reload" of our plugin), clicked
        // through a queued call: TeamSpeak may unload this DLL in that click, so none of our code may be on
        // the stack then.
        const QString title = c.value(QString::fromLatin1("window")).toString();
        const QString text  = c.value(QString::fromLatin1("text")).toString();
        const QString frame = c.value(QString::fromLatin1("frameLabel")).toString();
        const QString object = c.value(QString::fromLatin1("object")).toString();
        QAbstractButton* target = nullptr;
        for (QWidget* top : QApplication::topLevelWidgets()) {
            if (!top->isVisible())
                continue;
            if (!object.isEmpty() ? !top->objectName().startsWith(object) : !top->windowTitle().contains(title, Qt::CaseInsensitive))
                continue;
            for (QAbstractButton* b : top->findChildren<QAbstractButton*>()) {
                if (!b->isVisible() || withoutMnemonic(b->text()) != withoutMnemonic(text))
                    continue;
                if (!frame.isEmpty()) {
                    bool inFrame = false;
                    for (QLabel* l : b->parentWidget() ? b->parentWidget()->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly) : QList<QLabel*>())
                        inFrame = inFrame || l->text().contains(frame);
                    if (!inFrame)
                        continue;
                }
                target = b;
                break;
            }
            if (target)
                break;
        }
        say(QString::fromLatin1("click: \"%1\" in \"%2\"%3%4")
                .arg(text, object.isEmpty() ? title : object, target ? QString() : QString::fromLatin1(" not found"),
                     target && !target->isEnabled() ? QString::fromLatin1(" (disabled)") : QString()));
        if (target)
            QMetaObject::invokeMethod(target, "click", Qt::QueuedConnection);
        // "again": the same button once more after that many ms (e.g. Enabled: TeamSpeak unloads the plugin,
        // then loads it again). The string-based single shot keeps no code of this DLL (unlike a functor).
        const int again = c.value(QString::fromLatin1("again")).toInt(0);
        if (target && again > 0)
            QTimer::singleShot(again, target, SLOT(click()));
        return true;
    }
    if (cmd == QLatin1String("grabwin")) { // a visible top-level window by (part of) its title
        const QString title = c.value(QString::fromLatin1("title")).toString();
        for (QWidget* top : QApplication::topLevelWidgets()) {
            if (top->isVisible() && top->windowTitle().contains(title, Qt::CaseInsensitive)) {
                say(QString::fromLatin1("grabwin: \"%1\" -> %2").arg(top->windowTitle(), saveGrab(top, c.value(QString::fromLatin1("name")).toString(QString::fromLatin1("window")))));
                return true;
            }
        }
        say(QString::fromLatin1("grabwin: no window ") + title);
        return true;
    }
    if (cmd == QLatin1String("menus")) {
        if (QWidget* mw = m_chat->mainWindow()) {
            for (QMenu* menu : mw->findChildren<QMenu*>()) {
                if (c.value(QString::fromLatin1("show")).toBool()) // as if it were opened (TeamSpeak may update its items then)
                    QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
                QStringList items;
                for (QAction* a : menu->actions()) {
                    if (!a->text().isEmpty())
                        items << a->text() + (a->isEnabled() ? QString() : QString::fromLatin1(" (disabled)"));
                }
                const QString joined = items.join(QString::fromLatin1(" | "));
                if (joined.contains(QLatin1String("TS Media"), Qt::CaseInsensitive) || joined.contains(QLatin1String("Send files"), Qt::CaseInsensitive)
                    || menu->title().contains(QLatin1String("TS Media"), Qt::CaseInsensitive) || menu->title().contains(QLatin1String("Plugins"), Qt::CaseInsensitive))
                    say(QString::fromLatin1("menu \"%1\": %2").arg(menu->title(), joined));
            }
        }
        return true;
    }
    if (cmd == QLatin1String("windows")) {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (w->isVisible())
                say(QString::fromLatin1("window %1 #%2 \"%3\" %4x%5").arg(QString::fromLatin1(w->metaObject()->className()), w->objectName(), w->windowTitle()).arg(w->width()).arg(w->height()));
        }
        return true;
    }
    if (cmd == QLatin1String("setting")) {
        Settings&     s     = Settings::instance();
        const QString key   = c.value(QString::fromLatin1("key")).toString();
        const QJsonValue v  = c.value(QString::fromLatin1("value"));
        if (key == QLatin1String("revealSpoilers"))
            s.revealSpoilers = v.toBool();
        else if (key == QLatin1String("compressVideos"))
            s.compressVideos = v.toBool();
        else if (key == QLatin1String("compressVideosOverMB"))
            s.compressVideosOverMB = v.toInt();
        else if (key == QLatin1String("sendAsAlbum"))
            s.sendAsAlbum = v.toBool();
        else if (key == QLatin1String("autoDownloadMaxMB"))
            s.autoDownloadMaxMB = v.toInt();
        else if (key == QLatin1String("videoAutoDownloadMB"))
            s.videoAutoDownloadMB = v.toInt();
        else if (key == QLatin1String("dataSaver"))
            s.dataSaver = v.toBool();
        else if (key == QLatin1String("uploadMaxMB"))
            s.uploadMaxMB = v.toInt();
        else if (key == QLatin1String("uploadDirectory"))
            s.uploadDirectory = Settings::normalizeUploadDirectory(v.toString()); // Qt-allocated (from the JSON)
        // chat redesign
        else if (key == QLatin1String("chatLayout"))
            s.chatLayout = qBound(Settings::chatLayoutRange.min, v.toInt(), Settings::chatLayoutRange.max);
        else if (key == QLatin1String("chatGroupMessages"))
            s.chatGroupMessages = v.toBool();
        else if (key == QLatin1String("chatHoverActions"))
            s.chatHoverActions = v.toBool();
        else if (key == QLatin1String("chatAvatars"))
            s.chatAvatars = v.toBool();
        else if (key == QLatin1String("chatBubbles")) // 2.3 chat-visuals
            s.chatBubbles = v.toBool();
        else if (key == QLatin1String("chatOwnRight")) // 2.3.1
            s.chatOwnRight = v.toBool();
        else if (key == QLatin1String("chatMentions"))
            s.chatMentions = v.toBool();
        else if (key == QLatin1String("chatCollapseEvents"))
            s.chatCollapseEvents = v.toBool();
        else if (key == QLatin1String("chatLayoutIntroShown"))
            s.chatLayoutIntroShown = v.toBool();
        else if (key == QLatin1String("emojiButton"))
            s.emojiButton = v.toBool();
        else if (key == QLatin1String("hdEmoji"))
            s.hdEmoji = v.toBool();
        else {
            say(QString::fromLatin1("setting: unknown key ") + key);
            return true;
        }
        s.save();
        m_core->onDataSaverChanged();
        m_chat->refreshAll();
        say(QString::fromLatin1("setting: %1 set").arg(key));
        return true;
    }
    if (cmd == QLatin1String("connect")) {
        // Live pass B: TeamSpeak 3.6.2 crashes in its own device code (ts3client+0x7e7d33) when a new server
        // tab opens while a plugin's custom sound device is in use (music.devices): never both.
        if (selfTestCustomDevicesOn()) {
            say(QString::fromLatin1("connect: refused while music.devices is on (TeamSpeak crashes opening a tab then)"));
            return true;
        }
        const QByteArray nick = c.value(QString::fromLatin1("nick")).toString(QString::fromLatin1("TesterB")).toUtf8();
        // 2.7 live: "identity" is the name of one of the client's own identities (Tools > Identities), e.g. a test
        // identity made for the contacts checks; empty: the default one.
        const QByteArray identity = c.value(QString::fromLatin1("identity")).toString().toUtf8();
        uint64           tab  = 0;
        unsigned         err  = ts3::funcs.guiConnect
            ? ts3::funcs.guiConnect(PLUGIN_CONNECT_TAB_NEW, nick.constData(), "127.0.0.1:9987", "", nick.constData(), "", "", "", "", "", "", identity.constData(), "", "", &tab)
            : 1u;
        say(QString::fromLatin1("connect: error %1 tab %2%3").arg(err).arg(tab).arg(identity.isEmpty() ? QString() : QString::fromLatin1(" (identity \"%1\")").arg(QString::fromUtf8(identity))));
        return true;
    }
    if (cmd == QLatin1String("say")) {
        const QByteArray text = c.value(QString::fromLatin1("text")).toString().toUtf8();
        // 2.7 live: "sch" sends from another server tab of this client (e.g. a test identity's) while the visible tab
        // stays as it is, so that tab's own chat never shows (and never loads) the message.
        const uint64   from = c.contains(QString::fromLatin1("sch")) ? static_cast<uint64>(c.value(QString::fromLatin1("sch")).toInt()) : sch;
        const unsigned err  = ts3::funcs.requestSendChannelTextMsg(from, text.constData(), ts3::ownChannel(from), nullptr);
        say(QString::fromLatin1("say: error %1 (tab %2)").arg(err).arg(from));
        return true;
    }
    if (cmd == QLatin1String("quit")) {
        QAction* quit = nullptr;
        if (QWidget* mw = m_chat->mainWindow()) {
            for (QAction* a : mw->findChildren<QAction*>()) {
                if (a->shortcut() == QKeySequence(QString::fromLatin1("Ctrl+Q"))) {
                    quit = a;
                    break;
                }
            }
        }
        say(QString::fromLatin1("quit: action %1").arg(quit ? quit->text() : QString::fromLatin1("not found")));
        if (quit)
            QMetaObject::invokeMethod(quit, "trigger", Qt::QueuedConnection);
        finish(QString::fromLatin1("quit"));
        return false;
    }
    bool       handled = false;
    const bool result  = runPart2(cmd, c, &handled);
    if (handled)
        return result;
    const bool result3 = runPart3(cmd, c, &handled);
    if (handled)
        return result3;
    const bool result4 = runPart4(cmd, c, &handled); // chat redesign
    if (handled)
        return result4;
    const bool result6 = runPart6(cmd, c, &handled); // 2.3 live pass A
    if (handled)
        return result6;
    const bool result7 = runPart7(cmd, c, &handled); // 2.4 live pass A (link previews)
    if (handled)
        return result7;
    const bool result8 = runPart8(cmd, c, &handled); // 2.4 live pass B (click-to-load, network safety)
    if (handled)
        return result8;
    // 2.5 GIFs: gifs.list, gifs.open {by: mouse|key}, gifs.tab {page: emoji|gifs}, gifs.hover / gifs.focus {index},
    // gifs.key {name: Return|Space|Delete|Down|CtrlTab}, gifs.send {index, shift}, gifs.remove {index}, gifs.clear,
    // gifs.state; logged as "[test] gifs: ..." (counts only; uids hashed).
    // GIFs live pass: gifs.items (each item, its host or name), gifs.pickers (every picker shown and its parts),
    // gifs.footer, gifs.click {index, button: left|right, shift} (real mouse events on the grid), gifs.tip {index}
    // (the tile's tool tip as shown), gifs.menu (the options menu), gifs.scroll {y}, gifs.trigger {object} (a QAction by
    // objectName), gifs.savefile {name} (Save to GIFs of a Ready file, same tick), gifs.box {name, click} (the message box
    // shown: its texts, a grab, a button); gifs.open also gives its time.
    if (cmd.startsWith(QLatin1String("gifs."))) {
        ts3::log(QString::fromLatin1("[test] gifs: ") + runGifs(cmd, c));
        return true;
    }
    // 2.3 poll: {"cmd":"poll.post","question":"...","options":["a","b"],"multiple":false} {"cmd":"poll.vote","option":1}
    // {"cmd":"poll.retract"} {"cmd":"poll.retry"} {"cmd":"poll.log"} {"cmd":"poll.attach"} {"cmd":"poll.creator"}
    if (cmd.startsWith(QLatin1String("poll.")) && m_chat->polls()) {
        say(m_chat->polls()->testCommand(cmd, c));
        return true;
    }
    // 2.4 link previews: {"cmd":"links.log"} {"cmd":"links.click","index":0,"zone":"action|hide|body"} {"cmd":"links.auto"}
    // (2.5 player live pass: zone also consentPlay|consentBrowser|terms|privacy|question|notice|title|footer|play)
    // 2.5 YouTube player: {"cmd":"yt.state"} {"cmd":"yt.play","index":0} {"cmd":"yt.popup","index":0} {"cmd":"yt.stop"} {"cmd":"yt.spike"}
    if (cmd.startsWith(QLatin1String("yt.")) && m_chat->linkPreviews()) {
        say(m_chat->linkPreviews()->testCommand(cmd, c));
        return true;
    }
    if (cmd.startsWith(QLatin1String("links.")) && m_chat->linkPreviews()) {
        say(m_chat->linkPreviews()->testCommand(cmd, c));
        return true;
    }
    if (selfTestMusic(cmd, c, sch, this, [](const QString& text) { say(text); })) // 2.3 live music (selftestmusic.cpp)
        return true;
    if (selfTestV27b(cmd, c, m_chat, [](const QString& text) { say(text); })) // 2.7 Part B (selftestv27b.cpp)
        return true;
    if (selfTestFormat(cmd, c, m_chat->textSpoilers(), m_chat->inputFormat(), m_chat->visibleChatBrowser(), m_chat->m_inputs, [](const QString& text) { say(text); })) // 2.7 F1
        return true;
    if (selfTestDark(cmd, c, [](const QString& text) { say(text); })) // 2.7 dark mode (selftestdark.cpp)
        return true;
    // 2.6 chat proxy: proxy.state, proxy.set, proxy.toggle, proxy.test, proxy.find, proxy.records, ytplayer.netlog.
    if (cmd.startsWith(QLatin1String("proxy.")) || cmd == QLatin1String("ytplayer.netlog"))
        return runProxy(cmd, c);
    say(QString::fromLatin1("unknown command ") + cmd);
    return true;
}

namespace {

const char* modeText(proxy::Mode mode)
{
    switch (mode) {
    case proxy::Mode::Unset:
        return "unset";
    case proxy::Mode::System:
        return "windows";
    case proxy::Mode::Direct:
        return "direct";
    case proxy::Mode::Custom:
        return "custom";
    }
    return "unset";
}

const char* healthText(proxy::Health::State state)
{
    switch (state) {
    case proxy::Health::State::Unknown:
        return "unknown";
    case proxy::Health::State::Working:
        return "working";
    case proxy::Health::State::Down:
        return "down";
    case proxy::Health::State::Probation:
        return "probation";
    }
    return "unknown";
}

const char* toggleText(proxy::Toggle toggle)
{
    switch (toggle) {
    case proxy::Toggle::TurnedOn:
        return "turned on";
    case proxy::Toggle::TurnedOff:
        return "turned off";
    case proxy::Toggle::AlreadyOn:
        return "already on";
    case proxy::Toggle::AlreadyOff:
        return "already off";
    case proxy::Toggle::NotSetUp:
        break;
    }
    return "not set up";
}

} // namespace

// 2.6 chat proxy: the live run's commands (design 9.5). False when the command goes on by itself (test, find).
bool SelfTest::runProxy(const QString& cmd, const QJsonObject& c)
{
    const auto text = [&c](const char* key) { return c.value(QString::fromLatin1(key)).toString(); };
    const auto has  = [&c](const char* key) { return c.contains(QString::fromLatin1(key)); };
    if (cmd == QLatin1String("ytplayer.netlog")) {
        const QString path = text("path");
        if (path.contains(QLatin1String("proxy"), Qt::CaseInsensitive)) {
            say(QString::fromLatin1("ytplayer.netlog: refused (a path naming proxy reads as a proxy override in custom mode)"));
            return true;
        }
        const QString native = QDir::toNativeSeparators(path);
        QString       value;
        if (!path.isEmpty())
            value = QString::fromLatin1("--log-net-log=") + (native.contains(QLatin1Char(' ')) ? QLatin1Char('"') + native + QLatin1Char('"') : native);
        SetEnvironmentVariableW(L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", value.isEmpty() ? nullptr : reinterpret_cast<const wchar_t*>(value.utf16()));
        say(QString::fromLatin1("ytplayer.netlog: ") + (value.isEmpty() ? QString::fromLatin1("off") : value)
            + QString::fromLatin1(" (from the next player environment)"));
        return true;
    }
    proxy::Control* control = proxy::Control::current();
    if (!control) {
        say(cmd + QString::fromLatin1(": no proxy::Control"));
        return true;
    }
    if (cmd == QLatin1String("proxy.state")) {
        const std::shared_ptr<const proxy::Snapshot> s = proxy::snapshot();
        const proxy::WindowsStatus                   w = control->windowsStatus();
        QString line = QString::fromLatin1("proxy.state: mode %1 gen %2 (snapshot %3 gen %4 refused %5) health %6 last %7 paused %8 windows-failure %9")
                           .arg(QString::fromLatin1(modeText(control->mode())))
                           .arg(control->generation())
                           .arg(QString::fromLatin1(modeText(s->mode)))
                           .arg(s->generation)
                           .arg(QString::fromLatin1(proxy::failureName(s->refused)))
                           .arg(QString::fromLatin1(healthText(control->state())))
                           .arg(QString::fromLatin1(proxy::failureName(control->lastFailure())))
                           .arg(control->pausedLoads())
                           .arg(QString::fromLatin1(proxy::failureName(w.lastFailure)));
        if (const std::shared_ptr<proxy::Bridge> bridge = control->bridge()) {
            const proxy::Bridge::Counters k = bridge->counters();
            line += QString::fromLatin1(" bridge %1 upstream %2 threads %3 open %4 accepted %5 refused %6 busy %7 unauth %8")
                        .arg(QString::fromLatin1(bridge->isRunning() ? "running" : "stopped"))
                        .arg(QString::fromLatin1(bridge->hasUpstream() ? "set" : "none"))
                        .arg(bridge->liveThreads())
                        .arg(k.tunnelsOpen)
                        .arg(k.accepted)
                        .arg(k.refused)
                        .arg(k.busy)
                        .arg(k.unauthenticated);
        } else {
            line += QString::fromLatin1(control->bridgeFailed() ? " bridge failed" : " bridge none");
        }
        say(line);
        for (const QString& l : proxy::currentDiagnosticLines())
            say(QString::fromLatin1("proxy.state:   ") + l);
        return true;
    }
    if (cmd == QLatin1String("proxy.set")) {
        proxy::Config         next   = control->config();
        const proxy::Endpoint before = next.endpoint();
        if (has("on"))
            next.on = c.value(QString::fromLatin1("on")).toBool();
        if (has("whenOff"))
            next.whenOff = text("whenOff") == QLatin1String("direct") ? proxy::WhenOff::Direct : proxy::WhenOff::System;
        if (has("type"))
            next.type = text("type") == QLatin1String("http") ? proxy::Type::Http : proxy::Type::Socks5;
        if (has("host")) {
            if (!text("host").isEmpty() && proxy::hostError(text("host")) != proxy::HostError::None) {
                say(QString::fromLatin1("proxy.set: refused (not a proxy address)"));
                return true;
            }
            next.host = proxy::normalizeHost(text("host"));
        }
        if (has("port"))
            next.port = static_cast<quint16>(qBound(0, c.value(QString::fromLatin1("port")).toInt(), 65535));
        if (has("user"))
            next.user = text("user");
        if (!proxy::userValid(next.type, next.user)) {
            say(QString::fromLatin1("proxy.set: refused (the user name)"));
            return true;
        }
        if (has("password")) {
            QByteArray blob;
            if (!proxy::protect::seal(text("password"), next.endpoint(), &blob)) {
                say(QString::fromLatin1("proxy.set: Windows couldn't protect the password"));
                return true;
            }
            next.passwordBlob = blob;
        } else if (next.endpoint() != before) {
            next.passwordBlob.clear(); // the password follows its endpoint (S7)
        }
        const bool ok = control->save(next);
        say(QString::fromLatin1("proxy.set: %1, mode %2, gen %3, login %4, password %5")
                .arg(QString::fromLatin1(ok ? "saved" : "not saved"), QString::fromLatin1(modeText(control->mode())))
                .arg(control->generation())
                .arg(QString::fromLatin1(control->config().user.isEmpty() ? "no" : "yes"),
                     QString::fromLatin1(control->config().passwordBlob.isEmpty() ? "none" : "saved")));
        return true;
    }
    if (cmd == QLatin1String("proxy.toggle")) {
        const QString                origin = text("origin");
        const proxy::Control::Origin o      = origin == QLatin1String("menu")       ? proxy::Control::Origin::Menu
                                              : origin == QLatin1String("command")  ? proxy::Control::Origin::Command
                                              : origin == QLatin1String("settings") ? proxy::Control::Origin::Settings
                                                                                    : proxy::Control::Origin::Hotkey;
        const QString       to  = text("to");
        const quint64       sch = ts3::currentConnection();
        const proxy::Toggle t   = to == QLatin1String("on")    ? control->turnOn(o, sch)
                                  : to == QLatin1String("off") ? control->turnOff(o, sch)
                                                               : control->toggle(o, sch);
        say(QString::fromLatin1("proxy.toggle: %1, mode %2, gen %3")
                .arg(QString::fromLatin1(toggleText(t)), QString::fromLatin1(modeText(control->mode())))
                .arg(control->generation()));
        return true;
    }
    if (cmd == QLatin1String("proxy.test")) {
        const proxy::Config saved = control->config();
        if (!saved.saved()) {
            say(QString::fromLatin1("proxy.test: no chat proxy is saved"));
            return true;
        }
        auto* job = new proxy::TestRun(this); // a child: gone with the driver (its worker is pinned and joined at unload)
        QElapsedTimer clock;
        clock.start();
        connect(job, &proxy::TestRun::finished, this, [this, job, clock] {
            const proxy::TestResult r  = job->result();
            const bool              ok = proxy::testResultOk(r);
            if (proxy::Control* now = proxy::Control::current())
                now->noteTest(ok, r.failure, r.ms, true);
            say(QString::fromLatin1("proxy.test: %1 failure %2 step %3 status %4 %5 ms%6 (took %7 ms)")
                    .arg(QString::fromLatin1(ok ? "works" : "failed"), QString::fromLatin1(proxy::failureName(r.failure)),
                         QString::fromLatin1(proxy::stepName(r.step)))
                    .arg(r.status)
                    .arg(r.ms)
                    .arg(QString::fromLatin1(r.loginUnused ? " (login unused)" : ""))
                    .arg(clock.elapsed()));
            job->deleteLater();
            next(0);
        });
        if (!job->start(saved, proxy::protect::SecretBytes(), saved.passwordBlob)) {
            delete job;
            say(QString::fromLatin1("proxy.test: couldn't start"));
            return true;
        }
        say(QString::fromLatin1("proxy.test: running"));
        return false;
    }
    if (cmd == QLatin1String("proxy.find")) {
        proxy::FindRun::Options options;
        if (const std::shared_ptr<proxy::Bridge> bridge = control->bridge())
            options.bridgePort = bridge->port();
        auto* job = new proxy::FindRun(options, this);
        connect(job, &proxy::FindRun::finished, this, [this, job] {
            QStringList ports;
            for (quint16 port : job->found())
                ports << QString::number(port);
            say(QString::fromLatin1("proxy.find: ") + (ports.isEmpty() ? QString::fromLatin1("none") : ports.join(QLatin1Char(' '))));
            job->deleteLater();
            next(0);
        });
        if (!job->start()) {
            delete job;
            say(QString::fromLatin1("proxy.find: couldn't start"));
            return true;
        }
        return false;
    }
    if (cmd == QLatin1String("proxy.records")) {
        const std::shared_ptr<proxy::Bridge> bridge = control->bridge();
        if (!bridge) {
            say(QString::fromLatin1("proxy.records: no bridge"));
            return true;
        }
        const QString filter = text("client");
        const int     n      = c.value(QString::fromLatin1("n")).toInt(40);
        int           shown  = 0;
        for (const char client : {'f', 'u', 'p', 't'}) {
            if (!filter.isEmpty() && filter != QString(QLatin1Char(client)))
                continue;
            const QVector<proxy::Record> records = bridge->recent(client, 0);
            for (int i = qMax(0, records.size() - n); i < records.size(); ++i) {
                const proxy::Record& r = records.at(i);
                say(QString::fromLatin1("proxy.records: %1%2 %3 step %4 failure %5 code %6%7 up %8 down %9 %10 ms")
                        .arg(QLatin1Char(r.client))
                        .arg(r.id)
                        .arg(r.host, QString::fromLatin1(proxy::stepName(r.step)), QString::fromLatin1(proxy::failureName(r.failure)))
                        .arg(r.code)
                        .arg(QString::fromLatin1(r.loginUnused ? " loginUnused" : ""))
                        .arg(r.up)
                        .arg(r.down)
                        .arg(r.endMs ? qint64(r.endMs - r.startMs) : qint64(-1)));
                ++shown;
            }
        }
        const proxy::Bridge::Counters k = bridge->counters();
        QStringList                   failures;
        for (auto it = k.failures.constBegin(); it != k.failures.constEnd(); ++it)
            failures << QString::fromLatin1("%1 %2").arg(QString::fromLatin1(proxy::failureName(static_cast<proxy::Failure>(it.key())))).arg(it.value());
        say(QString::fromLatin1("proxy.records: %1 shown; failures: %2")
                .arg(shown)
                .arg(failures.isEmpty() ? QString::fromLatin1("none") : failures.join(QLatin1String(", "))));
        return true;
    }
    say(QString::fromLatin1("unknown command ") + cmd);
    return true;
}

void SelfTest::reactStep(const QString& key, int reaction, int left, int gapMs)
{
    PeerHub* hub = PeerHub::instance();
    if (!hub || !m_chat || !isLocal(ts3::currentConnection())) {
        say(QString::fromLatin1("react: stopped"));
        next(0);
        return;
    }
    const PeerHub::ReactError  error = hub->toggle(key, reaction, m_chat->currentTarget());
    const ReactionView::Entry  entry = hub->view(key).entry(reaction);
    say(QString::fromLatin1("react: %1 reaction %2 -> error %3, count %4 mine %5 (left %6)")
            .arg(key.left(24))
            .arg(reactionName(reaction))
            .arg(static_cast<int>(error))
            .arg(entry.count)
            .arg(entry.mine ? 1 : 0)
            .arg(left - 1));
    if (left <= 1) {
        next(0);
        return;
    }
    auto* t = new QTimer(this);
    t->setSingleShot(true);
    connect(t, &QTimer::timeout, this, [this, t, key, reaction, left, gapMs] {
        t->deleteLater();
        reactStep(key, reaction, left - 1, gapMs);
    });
    t->start(gapMs);
}

bool SelfTest::runPart2(const QString& cmd, const QJsonObject& c, bool* handled)
{
    *handled          = true;
    const uint64 sch  = ts3::currentConnection();
    PeerHub*     hub  = PeerHub::instance();
    const auto   name = [&c](const char* key, const char* fallback) { return c.value(QString::fromLatin1(key)).toString(QString::fromLatin1(fallback)); };

    if (cmd == QLatin1String("react")) {
        const QString key = findKey(name("name", ""));
        if (key.isEmpty() || !hub) {
            say(QString::fromLatin1("react: no entry or no hub for ") + name("name", ""));
            return true;
        }
        reactStep(key, reactionOf(c), qMax(1, c.value(QString::fromLatin1("times")).toInt(1)),
                  qMax(0, c.value(QString::fromLatin1("gapMs")).toInt(600)));
        return false;
    }
    if (cmd == QLatin1String("reactmany")) {
        const int     count    = qMax(1, c.value(QString::fromLatin1("count")).toInt(40));
        const int     reaction = reactionOf(c);
        const QString server   = ts3::serverUid(sch);
        const QStringList keys = m_core->keys();
        int done = 0, ok = 0;
        for (int i = keys.size() - 1; i >= 0 && done < count && hub; --i) {
            const MediaEntry* e = m_core->entry(keys.at(i));
            if (!e || e->link.serverUid != server)
                continue;
            ++done;
            if (hub->toggle(keys.at(i), reaction, m_chat->currentTarget()) == PeerHub::ReactError::None)
                ++ok;
        }
        say(QString::fromLatin1("reactmany: %1 toggles, %2 accepted").arg(done).arg(ok));
        return true;
    }
    if (cmd == QLatin1String("reactions")) {
        const QString key = findKey(name("name", ""));
        if (key.isEmpty() || !hub) {
            say(QString::fromLatin1("reactions: no entry for ") + name("name", ""));
            return true;
        }
        const ReactionView view = hub->view(key);
        QStringList        parts;
        for (const ReactionView::Entry& e : view.entries) { // row order
            if (e.count > 0 || e.mine)
                parts << QString::fromLatin1("%1:%2%3[%4]").arg(reactionName(e.reaction)).arg(e.count).arg(e.mine ? QString::fromLatin1("*") : QString()).arg(e.others.join(QLatin1Char(',')));
        }
        say(QString::fromLatin1("reactions: %1 %2 -> %3").arg(m_core->entry(key)->link.fileName, key.left(24), parts.isEmpty() ? QString::fromLatin1("none") : parts.join(QLatin1Char(' '))));
        return true;
    }
    // 2.3 text reactions: the newest message of the visible chat whose text contains "text".
    if (cmd == QLatin1String("textreact") || cmd == QLatin1String("textreactions")) {
        QTextBrowser*      browser = m_chat->visibleChatBrowser();
        ChatTextReactions* text    = m_chat->m_textReactions;
        TextReactHub*      texts   = TextReactHub::instance();
        int                block   = -1;
        for (QTextBlock b = browser ? browser->document()->lastBlock() : QTextBlock(); b.isValid() && block < 0; b = b.previous()) {
            if (textreactdoc::identify(b).text.contains(name("text", "")))
                block = b.blockNumber();
        }
        const QString key = block >= 0 && text ? text->keyOf(browser, block) : QString();
        if (key.isEmpty() || !texts) {
            say(QString::fromLatin1("%1: no message with \"%2\"").arg(cmd, name("text", "")));
            return true;
        }
        if (cmd == QLatin1String("textreact"))
            text->toggle(browser, key, reactionOf(c));
        QStringList parts;
        for (const ReactionView::Entry& e : texts->view(key).entries) {
            if (e.count > 0 || e.mine)
                parts << QString::fromLatin1("%1:%2%3[%4]").arg(reactionName(e.reaction)).arg(e.count).arg(e.mine ? QString::fromLatin1("*") : QString()).arg(e.others.join(QLatin1Char(',')));
        }
        say(QString::fromLatin1("%1: block %2 key %3 row %4 -> %5")
                .arg(cmd)
                .arg(block)
                .arg(key)
                .arg(textreactdoc::rowOf(browser->document()->findBlockByNumber(block)).exists() ? 1 : 0)
                .arg(parts.isEmpty() ? QString::fromLatin1("none") : parts.join(QLatin1Char(' '))));
        return true;
    }
    if (cmd == QLatin1String("peers")) {
        if (!hub) {
            say(QString::fromLatin1("peers: no hub"));
            return true;
        }
        const ChatTarget        t = m_chat->currentTarget();
        const peers::PresenceSummary s = hub->directory()->summary(t.sch, t.mode, t.clientId);
        say(QString::fromLatin1("peers: sch %1 own clid %2 channel %3 kind %4 has [%5] without [%6] checking [%7] text \"%8\"")
                .arg(t.sch)
                .arg(ts3::ownClientId(t.sch))
                .arg(ts3::ownChannel(t.sch))
                .arg(static_cast<int>(s.kind))
                .arg(s.has.join(QLatin1Char(',')), s.without.join(QLatin1Char(',')), s.checking.join(QLatin1Char(',')), peers::presenceText(s)));
        for (const QString& line : hub->diagnosticLines())
            say(QString::fromLatin1("peers diag: ") + line);
        return true;
    }
    if (cmd == QLatin1String("hint.inject")) { // 2.3.4: as if a peer's HELLO named this version {version, inChannel}
        const QString version   = c.value(QString::fromLatin1("version")).toString();
        const bool    inChannel = c.value(QString::fromLatin1("inChannel")).toBool(true);
        upd::Updater* updater   = upd::Updater::instance();
        say(QString::fromLatin1("peer hint: inject %1 inChannel %2 on sch %3 (updater %4)")
                .arg(version)
                .arg(inChannel ? 1 : 0)
                .arg(sch)
                .arg(!updater ? QString::fromLatin1("missing") : upd::Updater::builtIn() ? QString::fromLatin1("built in") : QString::fromLatin1("not built in")));
        if (updater)
            updater->notePeerVersion(sch, version, inChannel);
        return true;
    }
    if (cmd == QLatin1String("move")) { // our own client into another channel of this (localhost) server
        const uint64   cid = static_cast<uint64>(c.value(QString::fromLatin1("cid")).toDouble(1));
        const unsigned err = ts3::funcs.requestClientMove(sch, ts3::ownClientId(sch), cid, "", nullptr);
        say(QString::fromLatin1("move: to channel %1 (error %2)").arg(cid).arg(err));
        next(1500);
        return false;
    }
    if (cmd == QLatin1String("selfvar")) {
        const int var   = c.value(QString::fromLatin1("var")).toInt(-1);
        const int value = c.value(QString::fromLatin1("value")).toInt(0);
        // Only the microphone / speaker flags; never anything else of the user's client.
        if (var != CLIENT_INPUT_MUTED && var != CLIENT_INPUT_DEACTIVATED && var != CLIENT_OUTPUT_MUTED) {
            say(QString::fromLatin1("selfvar: refused %1").arg(var));
            return true;
        }
        const unsigned e1 = ts3::funcs.setClientSelfVariableAsInt(sch, static_cast<size_t>(var), value);
        const unsigned e2 = ts3::funcs.flushClientSelfUpdates(sch, nullptr);
        say(QString::fromLatin1("selfvar: %1 = %2 (error %3 / %4)").arg(var).arg(value).arg(e1).arg(e2));
        return true;
    }
    if (cmd == QLatin1String("vars")) {
        int muted = -1, deact = -1, hw = -1, out = -1;
        const anyID own = ts3::ownClientId(sch);
        ts3::funcs.getClientSelfVariableAsInt(sch, CLIENT_INPUT_MUTED, &muted);
        ts3::funcs.getClientSelfVariableAsInt(sch, CLIENT_INPUT_DEACTIVATED, &deact);
        ts3::funcs.getClientSelfVariableAsInt(sch, CLIENT_INPUT_HARDWARE, &hw);
        ts3::funcs.getClientSelfVariableAsInt(sch, CLIENT_OUTPUT_MUTED, &out);
        say(QString::fromLatin1("vars: sch %1 clid %2 input_muted %3 input_deactivated %4 input_hardware %5 output_muted %6").arg(sch).arg(own).arg(muted).arg(deact).arg(hw).arg(out));
        return true;
    }
    if (cmd == QLatin1String("command")) {
        const QByteArray text = name("text", "help").toUtf8();
        say(QString::fromLatin1("command: /tsmedia ") + QString::fromUtf8(text));
        ts3plugin_processCommand(sch, text.constData());
        next(800);
        return false;
    }
    if (cmd == QLatin1String("menuitem")) {
        const int     id   = c.value(QString::fromLatin1("id")).toInt(0);
        const QString nick = name("nick", "");
        anyID         clid = 0;
        if (!nick.isEmpty())
            clid = ts3::clientIdByNickname(sch, nick);
        say(QString::fromLatin1("menuitem: %1 on \"%2\" (clid %3)").arg(id).arg(nick).arg(clid));
        ts3plugin_onMenuItemEvent(sch, nick.isEmpty() ? PLUGIN_MENU_TYPE_GLOBAL : PLUGIN_MENU_TYPE_CLIENT, id, clid);
        next(800);
        return false;
    }
    if (cmd == QLatin1String("settings.tab")) {
        QWidget* dialog = m_hooks.settingsDialog ? m_hooks.settingsDialog() : nullptr;
        if (!dialog && m_hooks.openSettings) {
            m_hooks.openSettings();
            dialog = m_hooks.settingsDialog ? m_hooks.settingsDialog() : nullptr;
        }
        // 2.7 F3: the sidebar's pages. Old scripts' tab names still work: "General" is the Chat page, the others are
        // contained in the new names ("Privacy & updates": Privacy; Link previews and Updates have pages of their own).
        QListWidget* nav    = settingsNav(dialog);
        QString      wanted = name("name", "");
        if (wanted.compare(QLatin1String("General"), Qt::CaseInsensitive) == 0)
            wanted = QString::fromLatin1("Chat");
        else if (wanted.startsWith(QLatin1String("Privacy"), Qt::CaseInsensitive))
            wanted = QString::fromLatin1("Privacy");
        bool found = false;
        for (int i = 0; nav && i < nav->count() && !found; ++i) {
            if (!nav->isRowHidden(i) && nav->item(i)->text().contains(wanted, Qt::CaseInsensitive)) {
                nav->setCurrentRow(i);
                found = true;
                say(QString::fromLatin1("settings.tab: \"%1\" (%2x%3)").arg(nav->item(i)->text()).arg(dialog->width()).arg(dialog->height()));
            }
        }
        if (!found)
            say(QString::fromLatin1("settings.tab: none named ") + name("name", ""));
        next(1500);
        return false;
    }
    if (cmd == QLatin1String("grabobj")) {
        QWidget* w = topLevelByObject(name("object", "tsmedia"));
        say(QString::fromLatin1("grabobj: %1 -> %2")
                .arg(w ? QString::fromLatin1("%1 \"%2\" %3x%4").arg(w->objectName(), w->windowTitle()).arg(w->width()).arg(w->height()) : QString::fromLatin1("none"),
                     w ? saveGrab(w, name("name", "obj")) : QString()));
        return true;
    }
    if (cmd == QLatin1String("textdump")) {
        QWidget* w = topLevelByObject(name("object", "tsmedia"));
        QString  out;
        if (w) {
            for (QPlainTextEdit* e : w->findChildren<QPlainTextEdit*>())
                out += e->toPlainText() + QString::fromLatin1("\n-----\n");
            for (QTextEdit* e : w->findChildren<QTextEdit*>())
                out += e->toPlainText() + QString::fromLatin1("\n-----\n");
            out += describeWidgetTexts(w);
        }
        writeDebugText(name("name", "textdump"), out);
        say(QString::fromLatin1("textdump: %1 (%2 chars)").arg(w ? w->objectName() : QString::fromLatin1("no window")).arg(out.size()));
        return true;
    }
    if (cmd == QLatin1String("clipboard")) {
        const QString text = QApplication::clipboard() ? QApplication::clipboard()->text() : QString();
        writeDebugText(name("name", "clipboard"), text);
        say(QString::fromLatin1("clipboard: %1 chars").arg(text.size()));
        return true;
    }
    if (cmd == QLatin1String("toast")) {
        QTextBrowser* b     = m_chat->visibleChatBrowser();
        QWidget*      toast = nullptr;
        for (QWidget* w : b ? b->findChildren<QWidget*>(QString::fromLatin1("tsmediaUploadToast")) : QList<QWidget*>()) {
            if (w->isVisible())
                toast = w;
        }
        say(QString::fromLatin1("toast: %1 %2").arg(toast ? QString::fromLatin1("visible") : QString::fromLatin1("none"), toast ? saveGrab(toast, name("name", "toast")) : QString()));
        if (toast)
            say(QString::fromLatin1("toast texts: ") + describeWidgetTexts(toast));
        return true;
    }
    *handled = false;
    return true;
}

// ============================================================================================
// Part 3 of the 2.2 live test: replies and HD emoji. Real Qt events, delivered the way the platform
// would: a right-click (press, release, then a posted context menu event, so TeamSpeak's own menu opens
// from the event loop as it does for a mouse), keys into the chat input (ShortcutOverride, KeyPress,
// KeyRelease), mouse presses on reply lines and on a preview's add-reaction button.
//   msgs {last}                     logs the visible chat's messages as replydoc reads them
//   chatdump {name, last}           writes the last blocks (texts, links, pictures and their properties) to debug/<name>.txt
//   ctxmenu {find, nth, at: text|emoji|nick|preview, media}  right-click on a message (the nth newest whose text
//                                   contains find), on its first HD emoji, or on the newest preview of media
//   menu.log {name}  menu.pick {path:[...]}  menu.close   the open popup menu: logged (and grabbed), an item
//                                   chosen by keyboard (submenus with Right), closed with Esc
//   input.set {text}  input.log     the visible chat input's text; the reply bar's state
//   key {key, mods:[ctrl,alt,shift], text, target: input|popup|focus|<objectName>}   one key press
//   type {text, target}             one key press per character
//   grabwidget {object, up, name}   grabs a visible widget by objectName (prefix), or its up-th parent
//   replyline.click {nth, name}     clicks the nth newest reply line of the visible chat; logs the jump, grabs the flash
//   pm {nick, text}                 a private message to a client of this (localhost) server
//   scrollchat {to: top|bottom|<px>, block, offset}   (block: that block's top, plus offset px, at the view's top)
//   where                           the visible chat's scroll position and the block on top (part 5)
//   react.add {name}                hovers the newest preview named so, then clicks its add-reaction button
//   reactpicker {grab, index, more} the quick reaction picker: grab it, click a reaction, or "+"
//   react.row {name, pill | add}    clicks a pill (its index) or the add pill of the reaction row under a preview
//   clickobj {object}               clicks a visible button by objectName (prefix)
//   hotkey {keyword}                a plugin hotkey (ts3plugin_onHotkeyEvent), e.g. tsmedia_reply
//   quitin {ms}                     TeamSpeak's Quit action ms later; the script goes on meanwhile
//   selectmsg {find, nth, whole}    selects a message's text (whole: with its header) in the visible chat; key target "chat"
//   latemenu {find, delayMs}        a right-click only the plugin sees, then a plain menu like TeamSpeak's delayMs later
//   emojis                          HD emoji counts in the visible chat
//   setemoji {hdEmoji, jumboEmoji, emojiButton}   Settings values, saved and applied
//   input.unfocus                   the focus to the visible chat, as a click there would (an empty input then
//                                   holds TeamSpeak's "Enter Chat Message..."); logs the input 300 ms later
//   input.insert {text, keep}       the plugin's way into the chat input (ChatInputs::insert, as the emoji picker
//                                   and "Use in the chat input" do; keep: as Shift in the picker); logs it, and 700 ms later
//   input.expect {text}             PASS when the input holds exactly text, else FAIL (with the input's state)
//   input.focus {reason}            the focus to the input with reason other|mouse|tab|backtab|active|popup|shortcut;
//                                   logs it at once and 300 ms later (does TeamSpeak take its placeholder out then?)
// 2.2.1 open questions for the live run: TeamSpeak's placeholder out on the plugin's focus (reason other), its
// colour, and Ctrl+Z after an emoji never bringing it back:
//   {"cmd":"input.set","text":""} {"cmd":"input.unfocus"} {"cmd":"input.focus","reason":"other"} {"cmd":"input.log"}
//   (the same with "mouse" and "popup"), then {"cmd":"input.unfocus"} {"cmd":"input.insert","text":"\ud83d\ude00"}
//   {"cmd":"key","key":"Z","mods":["ctrl"]} {"cmd":"key","key":"Z","mods":["ctrl"]} {"cmd":"input.log"}  -> empty, no placeholder
// 2.2.1 placeholder check (an emoji went out as "<emoji>Enter Chat Message..."):
//   {"cmd":"input.set","text":""} {"cmd":"input.unfocus"} {"cmd":"input.log"}   -> the placeholder shown and learned
//   {"cmd":"clickobj","object":"tsmediaEmojiButton"} {"cmd":"type","text":"rocket","target":"popup"}
//   {"cmd":"key","key":"Return","target":"popup"} {"cmd":"input.expect","text":"\ud83d\ude80"}
//   {"cmd":"input.set","text":""} {"cmd":"input.unfocus"} {"cmd":"ctxmenu","at":"emoji"}
//   {"cmd":"menu.pick","path":["&Use in the chat input"]} {"cmd":"input.expect","text":"<that emoji>"}
//   {"cmd":"input.set","text":""} {"cmd":"input.unfocus"} {"cmd":"input.insert","text":"\ud83d\ude00"} {"cmd":"input.expect","text":"\ud83d\ude00"}
// ============================================================================================

void SelfTest::later(int ms, std::function<void()> fn)
{
    auto* t = new QTimer(this); // a child: stops with the driver (CRASH RULE)
    t->setSingleShot(true);
    connect(t, &QTimer::timeout, this, [t, fn = std::move(fn)] {
        t->deleteLater();
        fn();
    });
    t->start(qMax(0, ms));
}

namespace {

int keyCode(const QString& name)
{
    static const QHash<QString, int> keys = {
        {QString::fromLatin1("Return"), Qt::Key_Return},     {QString::fromLatin1("Enter"), Qt::Key_Enter},
        {QString::fromLatin1("Escape"), Qt::Key_Escape},     {QString::fromLatin1("Up"), Qt::Key_Up},
        {QString::fromLatin1("Down"), Qt::Key_Down},         {QString::fromLatin1("Left"), Qt::Key_Left},
        {QString::fromLatin1("Right"), Qt::Key_Right},       {QString::fromLatin1("Tab"), Qt::Key_Tab},
        {QString::fromLatin1("Space"), Qt::Key_Space},       {QString::fromLatin1("Backspace"), Qt::Key_Backspace},
        {QString::fromLatin1("Home"), Qt::Key_Home},         {QString::fromLatin1("End"), Qt::Key_End},
        {QString::fromLatin1("PageUp"), Qt::Key_PageUp},     {QString::fromLatin1("PageDown"), Qt::Key_PageDown},
        {QString::fromLatin1("Plus"), Qt::Key_Plus},         {QString::fromLatin1("Minus"), Qt::Key_Minus}, // 2.5 zoom live pass
        {QString::fromLatin1("Equal"), Qt::Key_Equal},       {QString::fromLatin1("Backtab"), Qt::Key_Backtab}, // 2.7 live
        {QString::fromLatin1("Menu"), Qt::Key_Menu},
    };
    if (keys.contains(name))
        return keys.value(name);
    if (name.size() == 1 && name.at(0).isLetterOrNumber())
        return name.at(0).toUpper().unicode();
    return 0;
}

void sendKey(QWidget* target, int key, Qt::KeyboardModifiers mods, const QString& text)
{
    const quint32 vk = (key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9') ? static_cast<quint32>(key) : 0u;
    QKeyEvent     over(QEvent::ShortcutOverride, key, mods, 0, vk, 0, text);
    QApplication::sendEvent(target, &over);
    QKeyEvent press(QEvent::KeyPress, key, mods, 0, vk, 0, text);
    QApplication::sendEvent(target, &press);
    QKeyEvent release(QEvent::KeyRelease, key, mods, 0, vk, 0, text);
    QApplication::sendEvent(target, &release);
}

void sendMouse(QWidget* w, QEvent::Type type, const QPoint& pos, Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent e(type, QPointF(pos), QPointF(w->mapTo(w->window(), pos)), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
    QApplication::sendEvent(w, &e);
}

QTextCharFormat charFormatAt(QTextDocument* doc, int position)
{
    QTextCursor cursor(doc);
    cursor.setPosition(position);
    cursor.setPosition(position + 1, QTextCursor::KeepAnchor);
    return cursor.charFormat();
}

// Scrolls b so that block shows (if it doesn't).
void ensureShown(QTextBrowser* b, const QTextBlock& block)
{
    const QRectF r   = b->document()->documentLayout()->blockBoundingRect(block);
    QScrollBar*  bar = b->verticalScrollBar();
    const int    h   = b->viewport()->height();
    if (r.top() < bar->value() || r.bottom() > bar->value() + h)
        bar->setValue(qBound(bar->minimum(), qRound(r.top()) - 40, bar->maximum()));
}

// The viewport rect of the character at position (its line's height).
QRect charRect(QTextBrowser* b, int position)
{
    QTextDocument*     doc    = b->document();
    const QTextBlock   tb     = doc->findBlock(position);
    const QTextLayout* layout = tb.layout();
    if (!layout)
        return {};
    const int       rel  = position - tb.position();
    const QTextLine line = layout->lineForTextPosition(rel);
    if (!line.isValid())
        return {};
    const QRectF br = doc->documentLayout()->blockBoundingRect(tb);
    const qreal  x1 = line.cursorToX(rel);
    const qreal  x2 = line.cursorToX(rel + 1);
    return QRectF(br.left() + qMin(x1, x2) - b->horizontalScrollBar()->value(), br.top() + line.y() - b->verticalScrollBar()->value(), qMax(1.0, qAbs(x2 - x1)),
                  line.height())
        .toAlignedRect();
}

QString visible(const QString& text)
{
    QString out;
    for (const QChar ch : text) {
        const ushort u = ch.unicode();
        if (u < 0x20 || u == 0x2028 || u == 0x2029 || u == 0x200b || u == 0x2060 || u == 0xfffc || (u >= 0x200e && u <= 0x200f) || (u >= 0x202a && u <= 0x202e))
            out += QString::fromLatin1("\\u%1").arg(u, 4, 16, QLatin1Char('0'));
        else
            out += ch;
    }
    return out;
}

// 2.7.2 live (D6): how many formats nested in f's properties (a module's kept formats, lists and maps of them) carry
// dark mode's kOriginal.
int nestedDark(const QTextFormat& f, int depth)
{
    if (depth > 8)
        return 0;
    int        n     = 0;
    const auto visit = [&n, depth](const QVariant& v, const auto& self) -> void {
        if (v.userType() == QMetaType::QTextFormat) {
            const QTextFormat g = qvariant_cast<QTextFormat>(v);
            n += (g.hasProperty(darkchat::kOriginal) ? 1 : 0) + nestedDark(g, depth + 1);
        } else if (v.userType() == QMetaType::QVariantList) {
            for (const QVariant& e : v.toList())
                self(e, self);
        } else if (v.userType() == QMetaType::QVariantMap) {
            const QVariantMap m = v.toMap();
            for (auto it = m.cbegin(); it != m.cend(); ++it)
                self(it.value(), self);
        }
    };
    const QMap<int, QVariant> props = f.properties();
    for (auto it = props.cbegin(); it != props.cend(); ++it)
        visit(it.value(), visit);
    return n;
}

QString describeFormat(const QTextCharFormat& f)
{
    QStringList parts;
    if (f.isAnchor())
        parts << QString::fromLatin1("href=") + f.anchorHref().left(160);
    if (f.isImageFormat()) {
        const QTextImageFormat img = f.toImageFormat();
        parts << QString::fromLatin1("img=%1 %2x%3").arg(img.name().left(80)).arg(img.width()).arg(img.height());
        if (emojiformat::isHd(f)) {
            parts << QString::fromLatin1("hd orig=\"%1\" emoticon=%2 jumbo=%3")
                         .arg(visible(emojiformat::originalText(f)), emojiformat::emoticonName(f))
                         .arg(f.boolProperty(emojiformat::kJumbo) ? 1 : 0);
        }
        if (f.hasProperty(replydoc::kObjectProperty)) {
            QStringList runs;
            const QVariantList list = f.property(replydoc::kRunsProperty).toList();
            for (int i = 0; i + 1 < list.size(); i += 2) {
                const QTextCharFormat rf = qvariant_cast<QTextFormat>(list.at(i + 1)).toCharFormat();
                QString           run  = QLatin1Char('"') + visible(list.at(i).toString()) + QLatin1Char('"');
                if (rf.isAnchor())
                    run += QString::fromLatin1("{href=") + rf.anchorHref().left(120) + QLatin1Char('}');
                if (rf.isImageFormat())
                    run += QString::fromLatin1("{img=") + rf.toImageFormat().name() + (emojiformat::isHd(rf) ? QString::fromLatin1(" hd") : QString()) + QLatin1Char('}');
                runs << run;
            }
            parts << QString::fromLatin1("REPLYLINE runs=[") + runs.join(QLatin1Char(' ')) + QLatin1Char(']');
        }
    }
    // Chat redesign: our pictures and texts (the TeamSpeak runs they keep), and what we recoloured.
    if (layoutformat::isOurs(f)) {
        QStringList        runs;
        const QVariantList list = layoutformat::runsOf(f);
        for (int i = 0; i + 1 < list.size(); i += 2) {
            const QTextCharFormat rf = qvariant_cast<QTextFormat>(list.at(i + 1)).toCharFormat();
            QString           run  = QLatin1Char('"') + visible(list.at(i).toString()) + QLatin1Char('"');
            if (rf.isAnchor())
                run += QString::fromLatin1("{href=") + rf.anchorHref().left(120) + QLatin1Char('}');
            if (rf.isImageFormat())
                run += QString::fromLatin1("{img=") + rf.toImageFormat().name() + QLatin1Char('}');
            if (rf.foreground().style() != Qt::NoBrush)
                run += QString::fromLatin1("{fg=") + rf.foreground().color().name() + QLatin1Char('}');
            if (rf.hasProperty(darkchat::kOriginal))
                run += QString::fromLatin1("{DARKORIG=") + QColor::fromRgba(rf.property(darkchat::kOriginal).toUInt()).name() + QLatin1Char('}');
            runs << run;
        }
        parts << QString::fromLatin1("LAYOUT kind=%1 time=%2 runs=[%3]").arg(static_cast<int>(layoutformat::kindOf(f))).arg(f.stringProperty(layoutformat::kTime), runs.join(QLatin1Char(' ')));
    }
    if (f.hasProperty(layoutformat::kApplied))
        parts << QString::fromLatin1("APPLIED");
    if (autolinkdoc::isAutoLink(f)) // 2.7.5: a bare web address TS Media linked
        parts << QString::fromLatin1("AUTOLINK");
    // 2.7.2 live: the text style dark mode maps back (D5/D9): no colour is "fg=-", the weight is always shown ("w=-": none).
    parts << (f.foreground().style() != Qt::NoBrush ? QString::fromLatin1("fg=") + f.foreground().color().name() : QString::fromLatin1("fg=-"));
    if (f.hasProperty(darkchat::kOriginal)) // 2.7.1: the colour dark mode gives back at off
        parts << QString::fromLatin1("DARKORIG=") + QColor::fromRgba(f.property(darkchat::kOriginal).toUInt()).name();
    if (const int nested = nestedDark(f, 0)) // 2.7.2 live (D6): kOriginal inside a format a module keeps
        parts << QString::fromLatin1("NESTED_DARKORIG=%1").arg(nested);
    if (f.fontItalic())
        parts << QString::fromLatin1("it=1");
    parts << (f.hasProperty(QTextFormat::FontWeight) ? QString::fromLatin1("w=%1").arg(f.fontWeight()) : QString::fromLatin1("w=-"));
    if (f.fontUnderline())
        parts << QString::fromLatin1("ul=1");
    if (f.hasProperty(QTextFormat::FontPointSize))
        parts << QString::fromLatin1("sz=%1pt").arg(f.fontPointSize());
    if (f.hasProperty(QTextFormat::FontPixelSize))
        parts << QString::fromLatin1("sz=%1px").arg(f.intProperty(QTextFormat::FontPixelSize));
    if (f.hasProperty(QTextFormat::FontSizeAdjustment))
        parts << QString::fromLatin1("szadj=%1").arg(f.intProperty(QTextFormat::FontSizeAdjustment));
    if (f.hasProperty(QTextFormat::TextVerticalAlignment))
        parts << QString::fromLatin1("va=%1").arg(f.intProperty(QTextFormat::TextVerticalAlignment));
    return parts.join(QLatin1Char(' '));
}

// Chat redesign: a block format as the layout sets it (TeamSpeak's own: "-").
QString describeBlock(const QTextBlockFormat& f)
{
    QStringList parts;
    if (f.hasProperty(layoutformat::kKind))
        parts << QString::fromLatin1("row=%1 tag=%2").arg(f.intProperty(layoutformat::kKind)).arg(f.intProperty(layoutformat::kBlockTag));
    if (f.hasProperty(QTextFormat::BlockLeftMargin) || f.hasProperty(QTextFormat::TextIndent))
        parts << QString::fromLatin1("left=%1 indent=%2").arg(f.leftMargin()).arg(f.textIndent());
    if (f.hasProperty(QTextFormat::BlockTopMargin))
        parts << QString::fromLatin1("top=%1").arg(f.topMargin());
    if (f.hasProperty(QTextFormat::LineHeightType))
        parts << QString::fromLatin1("line=%1/%2").arg(f.lineHeight()).arg(f.lineHeightType());
    return parts.isEmpty() ? QString::fromLatin1("-") : parts.join(QLatin1Char(' '));
}

} // namespace

bool SelfTest::runPart3(const QString& cmd, const QJsonObject& c, bool* handled)
{
    *handled          = true;
    const uint64 sch  = ts3::currentConnection();
    const auto   str  = [&c](const char* key, const char* fallback) { return c.value(QString::fromLatin1(key)).toString(QString::fromLatin1(fallback)); };
    QTextBrowser* b   = m_chat->visibleChatBrowser();
    const auto input  = [this]() -> QTextEdit* {
        for (const QPointer<QWidget>& w : m_chat->m_inputs) {
            if (w && w->isVisible()) {
                if (auto* e = qobject_cast<QTextEdit*>(w.data()))
                    return e;
            }
        }
        return nullptr;
    };
    const auto widgetNamed = [](const QString& prefix) -> QWidget* {
        for (QWidget* w : QApplication::allWidgets()) {
            if (w->isVisible() && w->objectName().startsWith(prefix))
                return w;
        }
        return nullptr;
    };
    // 2.2.1: the input's text, focus and what ChatInputs knows of TeamSpeak's placeholder in it.
    const QPointer<ChatIntegration> integration = m_chat;
    const auto inputState = [integration](QTextEdit* e) -> QString {
        if (!e)
            return QString::fromLatin1("no input");
        ChatInputs* inputs = integration && integration->m_emoji ? integration->m_emoji->inputs() : nullptr;
        return QString::fromLatin1("\"%1\" focus %2 placeholder \"%3\" shown %4 pending %5")
            .arg(visible(e->toPlainText()))
            .arg(e->hasFocus() ? 1 : 0)
            .arg(inputs ? visible(inputs->placeholder(e)) : QString::fromLatin1("?"))
            .arg(inputs && inputs->showsPlaceholder(e) ? 1 : 0)
            .arg(inputs && inputs->hasPending(e) ? 1 : 0);
    };
    const auto targetOf = [&](const QString& t) -> QWidget* {
        if (t.isEmpty() || t == QLatin1String("input"))
            return input();
        if (t == QLatin1String("popup")) {
            QWidget* p = QApplication::activePopupWidget();
            return p ? (p->focusWidget() ? p->focusWidget() : p) : nullptr;
        }
        if (t == QLatin1String("focus"))
            return QApplication::focusWidget();
        if (t == QLatin1String("chat"))
            return b;
        return widgetNamed(t);
    };
    const auto modsOf = [&c]() {
        Qt::KeyboardModifiers mods = Qt::NoModifier;
        for (const QJsonValue& v : c.value(QString::fromLatin1("mods")).toArray()) {
            const QString m = v.toString();
            if (m == QLatin1String("ctrl"))
                mods |= Qt::ControlModifier;
            else if (m == QLatin1String("alt"))
                mods |= Qt::AltModifier;
            else if (m == QLatin1String("shift"))
                mods |= Qt::ShiftModifier;
        }
        return mods;
    };
    // The nth newest message block of b whose text (or file label) contains find.
    const auto findMessage = [&c, &str](QTextBrowser* browser) -> QTextBlock {
        const QString find = str("find", "");
        int           nth  = c.value(QString::fromLatin1("nth")).toInt(0);
        for (QTextBlock tb = browser->document()->lastBlock(); tb.isValid(); tb = tb.previous()) {
            if (!tb.isVisible())
                continue;
            const replydoc::Message m = replydoc::parseBlock(tb);
            if (m.block < 0)
                continue;
            if (!find.isEmpty() && !(m.text + QLatin1Char(' ') + m.mediaLabel).contains(find, Qt::CaseInsensitive))
                continue;
            if (nth-- > 0)
                continue;
            return tb;
        }
        return QTextBlock();
    };

    if (cmd == QLatin1String("msgs")) {
        if (!b) {
            say(QString::fromLatin1("msgs: no visible chat"));
            return true;
        }
        const QVector<replydoc::Message> ms   = replydoc::scan(b->document());
        const int                        last = c.value(QString::fromLatin1("last")).toInt(12);
        say(QString::fromLatin1("msgs: %1 messages, %2 blocks, scroll %3/%4").arg(ms.size()).arg(b->document()->blockCount()).arg(b->verticalScrollBar()->value()).arg(b->verticalScrollBar()->maximum()));
        for (int i = qMax(0, ms.size() - last); i < ms.size(); ++i) {
            const replydoc::Message& m = ms.at(i);
            say(QString::fromLatin1("msg %1 block %2 nick \"%3\" uid %4 time %5 text \"%6\" media \"%7\" quote %8 restyled %9")
                    .arg(i)
                    .arg(m.block)
                    .arg(m.nick, m.uid.isEmpty() ? QString::fromLatin1("-") : QString::fromLatin1("yes"))
                    .arg(m.minutes)
                    .arg(visible(m.text.left(80)), m.mediaLabel.left(60))
                    .arg(m.hasQuote ? QString::fromLatin1("{%1 @%2 \"%3\"%4}").arg(m.quote.nick).arg(m.quote.minutes).arg(visible(m.quote.snippet.left(70)), m.quote.media ? QString::fromLatin1(" media") : QString())
                                    : QString::fromLatin1("-"))
                    .arg(m.restyled ? 1 : 0));
        }
        return true;
    }
    if (cmd == QLatin1String("chatdump")) {
        // 2.7.2 live: object "InfoFrame" (the info panel) or "msgTextBrowser" (a poke window): that view instead of the chat.
        QTextEdit*    view   = b;
        const QString object = str("object", "");
        if (!object.isEmpty()) {
            view = nullptr;
            for (QWidget* w : QApplication::allWidgets()) {
                auto* e = qobject_cast<QTextEdit*>(w);
                if (e && e->objectName() == object && (!view || (e->isVisible() && !view->isVisible())))
                    view = e;
            }
        }
        if (!view) {
            say(QString::fromLatin1("chatdump: no view %1").arg(object.isEmpty() ? QString::fromLatin1("(visible chat)") : object));
            return true;
        }
        QTextDocument* doc  = view->document();
        const int      last = c.value(QString::fromLatin1("last")).toInt(10);
        // Chat redesign: the undo stack (never changed by us) and each block's format. 2.7.2 live: the view's own char format.
        QString out = QString::fromLatin1("undo/redo enabled %1, %2 blocks\ncursor format: %3\n")
                          .arg(doc->isUndoRedoEnabled() ? 1 : 0)
                          .arg(doc->blockCount())
                          .arg(describeFormat(view->currentCharFormat()));
        for (QTextBlock tb = doc->findBlockByNumber(qMax(0, doc->blockCount() - last)); tb.isValid(); tb = tb.next()) {
            out += QString::fromLatin1("== block %1 visible %2 pos %3 len %4 format %5 | bcf %6\n")
                       .arg(tb.blockNumber())
                       .arg(tb.isVisible() ? 1 : 0)
                       .arg(tb.position())
                       .arg(tb.length())
                       .arg(describeBlock(tb.blockFormat()), describeFormat(tb.charFormat()));
            for (auto it = tb.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (!f.isValid())
                    continue;
                out += QString::fromLatin1("  [%1] \"%2\" %3\n").arg(f.position()).arg(visible(f.text().left(400)), describeFormat(f.charFormat()));
            }
        }
        writeDebugText(str("name", "chatdump"), out);
        say(QString::fromLatin1("chatdump: %1 chars").arg(out.size()));
        return true;
    }
    if (cmd == QLatin1String("ctxmenu")) {
        if (!b) {
            say(QString::fromLatin1("ctxmenu: no visible chat"));
            return true;
        }
        const QString at = str("at", "text");
        QPoint        pos(-1, -1);
        QString       what;
        if (at == QLatin1String("preview")) {
            const QString key  = findKey(str("media", ""));
            auto*         view = m_chat->viewFor(b);
            if (key.isEmpty() || !view) {
                say(QString::fromLatin1("ctxmenu: no entry for ") + str("media", ""));
                return true;
            }
            m_chat->ensurePositions(*view);
            const QVector<int> positions = view->positionsByKey.value(key);
            if (positions.isEmpty()) {
                say(QString::fromLatin1("ctxmenu: no preview of ") + str("media", ""));
                return true;
            }
            ensureShown(b, b->document()->findBlock(positions.first()));
            m_chat->ensurePositions(*view);
            QRectF r = m_chat->previewRect(b, positions.first(), QSizeF(view->formatSizes.value(key)));
            if (m_chat->m_reactions)
                r = m_chat->m_reactions->pictureRect(b, key, r);
            pos  = r.center().toPoint();
            what = QString::fromLatin1("preview of ") + m_core->entry(key)->link.fileName;
        } else {
            const QTextBlock tb = findMessage(b);
            if (!tb.isValid()) {
                say(QString::fromLatin1("ctxmenu: no message with \"%1\"").arg(str("find", "")));
                return true;
            }
            ensureShown(b, tb);
            const replydoc::Message m = replydoc::parseBlock(tb);
            int                     p = -1;
            if (at == QLatin1String("emoji")) {
                for (int q = m.textStart; q < tb.position() + tb.length() - 1 && p < 0; ++q) {
                    if (emojiformat::isHd(charFormatAt(b->document(), q)))
                        p = q;
                }
            } else if (at == QLatin1String("autolink") || at == QLatin1String("tslink")) {
                // 2.7.5 live: the first character of the message's first link of ours (autolink) or of TeamSpeak's own web
                // link (tslink): TeamSpeak's menu reads the anchor there.
                const bool ours = at == QLatin1String("autolink");
                for (int q = m.textStart; q < tb.position() + tb.length() - 1 && p < 0; ++q) {
                    const QTextCharFormat f = charFormatAt(b->document(), q);
                    if (f.isAnchor() && f.anchorHref().startsWith(QLatin1String("http"), Qt::CaseInsensitive) && autolinkdoc::isAutoLink(f) == ours)
                        p = q;
                }
            } else if (at == QLatin1String("nick")) { // the header's client link (TeamSpeak's own client menu)
                for (int q = tb.position(); q < m.textStart && p < 0; ++q) {
                    const QTextCharFormat f = charFormatAt(b->document(), q);
                    if (f.isAnchor() && f.anchorHref().startsWith(QLatin1String("client://")))
                        p = layoutformat::isOurs(f) ? q : q + 2; // chat redesign: the head picture is that link
                }
            } else {
                p = qMin(m.textStart + 1, tb.position() + tb.length() - 2);
            }
            if (p < 0) {
                say(QString::fromLatin1("ctxmenu: nothing to click (%1) in block %2").arg(at).arg(tb.blockNumber()));
                return true;
            }
            const QRect r = charRect(b, p);
            pos           = r.center();
            what          = QString::fromLatin1("%1 of block %2 (\"%3\")").arg(at).arg(tb.blockNumber()).arg(visible(m.text.left(40)));
        }
        QWidget*     vp     = b->viewport();
        const QPoint global = vp->mapToGlobal(pos);
        say(QString::fromLatin1("ctxmenu: %1 at %2,%3").arg(what).arg(pos.x()).arg(pos.y()));
        sendMouse(vp, QEvent::MouseButtonPress, pos, Qt::RightButton, Qt::RightButton);
        sendMouse(vp, QEvent::MouseButtonRelease, pos, Qt::RightButton, Qt::NoButton);
        QCoreApplication::postEvent(vp, new QContextMenuEvent(QContextMenuEvent::Mouse, pos, global, Qt::NoModifier));
        next(c.value(QString::fromLatin1("ms")).toInt(900)); // the menu opens from the event loop (TeamSpeak's may run its own loop)
        return false;
    }
    // 2.7.5 live: bare web addresses as links.
    //   {"cmd":"autolink.dump"}   the module's counters, every chat's links of ours and pending work; the visible chat's
    //                             links (block, text, href) also to debug/<name>.txt
    //   {"cmd":"link.click","find":"<text of the message>","kind":"auto|ts","n":0}   one left click on the message's nth
    //                             link of ours (auto) or of TeamSpeak's (ts), with the real pointer there (TeamSpeak's
    //                             handler reads the anchor under it). Refused unless browser.capture is on and the link
    //                             goes to example.com, example.org or example.net (or a name under them).
    //   {"cmd":"ctxmenu","at":"autolink|tslink","find":"..."}   the menu on the message's first link of ours or of TeamSpeak's
    if (cmd == QLatin1String("autolink.dump")) {
        ChatAutoLink* links = m_chat->autoLinks();
        if (!links) {
            say(QString::fromLatin1("autolink.dump: no module"));
            return true;
        }
        const ChatAutoLink::Stats st = links->stats();
        say(QString::fromLatin1("autolink.dump: made %1, steps %2, 0 ms passes %3, blocks read %4, restyles asked %5, longest pass %6 us, longest edit block %7 us, edit blocks %8")
                .arg(st.links)
                .arg(st.steps)
                .arg(st.early)
                .arg(st.blocksRead)
                .arg(st.restyles)
                .arg(st.maxStepUs)
                .arg(st.maxEditUs)
                .arg(st.edits));
        for (auto it = m_chat->m_views.constBegin(); it != m_chat->m_views.constEnd(); ++it) {
            if (!it->browser)
                continue;
            say(QString::fromLatin1("autolink.dump: chat %1%2: %3 link(s), pending %4")
                    .arg(it->number)
                    .arg(it->browser == b ? QString::fromLatin1(" (visible)") : QString())
                    .arg(autolinkdoc::count(it->browser->document()))
                    .arg(links->hasWork(it->browser) ? 1 : 0));
        }
        const QStringList lines = b ? links->describe(b) : QStringList();
        for (int i = 0; i < lines.size() && i < 40; ++i)
            say(QString::fromLatin1("autolink.dump: ") + visible(lines.at(i)));
        writeDebugText(str("name", "autolinkdump"), lines.join(QLatin1Char('\n')));
        return true;
    }
    if (cmd == QLatin1String("link.click")) {
        if (!m_browserCapture) {
            say(QString::fromLatin1("link.click: refused: browser.capture is off (no click may reach a browser)"));
            return true;
        }
        const QTextBlock tb = b ? findMessage(b) : QTextBlock();
        if (!tb.isValid()) {
            say(QString::fromLatin1("link.click: no message with \"%1\"").arg(str("find", "")));
            return true;
        }
        const bool              ours = str("kind", "auto") == QLatin1String("auto");
        const int               nth  = c.value(QString::fromLatin1("n")).toInt(0);
        const replydoc::Message m    = replydoc::parseBlock(tb);
        // The message's web links of that kind (one link over several fragments is one).
        QVector<QPair<int, QString>> found; // first position, href
        int                          lastEnd = -1;
        for (auto it = tb.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (!f.isValid() || f.position() + f.length() <= m.textStart)
                continue;
            const QTextCharFormat cf = f.charFormat();
            if (!cf.isAnchor() || !cf.anchorHref().startsWith(QLatin1String("http"), Qt::CaseInsensitive) || autolinkdoc::isAutoLink(cf) != ours)
                continue;
            if (!found.isEmpty() && found.last().second == cf.anchorHref() && lastEnd == f.position()) {
                lastEnd = f.position() + f.length();
                continue;
            }
            found.append({qMax(f.position(), m.textStart), cf.anchorHref()});
            lastEnd = f.position() + f.length();
        }
        if (nth < 0 || nth >= found.size()) {
            say(QString::fromLatin1("link.click: block %1 has %2 %3 link(s), no #%4").arg(tb.blockNumber()).arg(found.size()).arg(ours ? QString::fromLatin1("auto") : QString::fromLatin1("ts")).arg(nth));
            return true;
        }
        const QString href = found.at(nth).second;
        const QString host = QUrl(href).host().toLower();
        bool          safe = false;
        for (const char* reserved : {"example.com", "example.org", "example.net"})
            safe = safe || host == QLatin1String(reserved) || host.endsWith(QLatin1Char('.') + QLatin1String(reserved));
        if (!safe) {
            say(QString::fromLatin1("link.click: refused: %1 is not an example.com, .org or .net address").arg(href));
            return true;
        }
        ensureShown(b, tb);
        const QPoint pos = charRect(b, found.at(nth).first + 1).center();
        if (b->anchorAt(pos) != href) {
            say(QString::fromLatin1("link.click: refused: the anchor at %1,%2 is \"%3\", not %4").arg(pos.x()).arg(pos.y()).arg(b->anchorAt(pos), href));
            return true;
        }
        QWidget* vp = b->viewport();
        QCursor::setPos(vp->mapToGlobal(pos)); // TeamSpeak's handler reads the anchor under the real pointer
        sendMouse(vp, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
        sendMouse(vp, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
        sendMouse(vp, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
        say(QString::fromLatin1("link.click: %1 link #%2 of block %3 -> %4 at %5,%6 (pointer %7)")
                .arg(ours ? QString::fromLatin1("auto") : QString::fromLatin1("ts"))
                .arg(nth)
                .arg(tb.blockNumber())
                .arg(href)
                .arg(pos.x())
                .arg(pos.y())
                .arg(vp->cursor().shape() == Qt::PointingHandCursor ? QString::fromLatin1("pointing hand") : QString::number(vp->cursor().shape())));
        next(c.value(QString::fromLatin1("ms")).toInt(900)); // TeamSpeak's dialog (or the open) comes from the event loop
        return false;
    }
    // 2.7 live: the keyboard's menu on a message (as the Menu key or Shift+F10 with the text cursor in it): the
    // text cursor goes into the newest message containing find, then a keyboard context-menu event to the chat.
    if (cmd == QLatin1String("msgmenu")) {
        const QTextBlock tb = b ? findMessage(b) : QTextBlock();
        if (!tb.isValid()) {
            say(QString::fromLatin1("msgmenu: no message with \"%1\"").arg(str("find", "")));
            return true;
        }
        ensureShown(b, tb);
        QTextCursor cursor(tb);
        cursor.setPosition(qMin(tb.position() + tb.length() - 1, replydoc::parseBlock(tb).textStart + 1));
        b->setTextCursor(cursor);
        b->setFocus(Qt::OtherFocusReason);
        const QPoint at = b->cursorRect().center();
        QCoreApplication::postEvent(b, new QContextMenuEvent(QContextMenuEvent::Keyboard, at, b->viewport()->mapToGlobal(at), Qt::NoModifier));
        say(QString::fromLatin1("msgmenu: block %1, keyboard menu posted").arg(tb.blockNumber()));
        next(c.value(QString::fromLatin1("ms")).toInt(900));
        return false;
    }
    if (cmd == QLatin1String("latemenu")) {
        // A chat menu that TeamSpeak builds late (seen once on a nickname: TeamSpeak's client menu came after the
        // plugin's own small menu). The right-click goes to the plugin's filter only; TeamSpeak never sees it, and
        // a plain menu like TeamSpeak's pops up delayMs later at the same place.
        const QTextBlock tb = b ? findMessage(b) : QTextBlock();
        if (!tb.isValid()) {
            say(QString::fromLatin1("latemenu: no message with \"%1\"").arg(str("find", "")));
            return true;
        }
        ensureShown(b, tb);
        const replydoc::Message m      = replydoc::parseBlock(tb);
        const QPoint            pos    = charRect(b, qMin(m.textStart + 1, tb.position() + tb.length() - 2)).center();
        QWidget*                vp     = b->viewport();
        const QPoint            global = vp->mapToGlobal(pos);
        QContextMenuEvent       event(QContextMenuEvent::Mouse, pos, global, Qt::NoModifier);
        m_chat->eventFilter(vp, &event);
        const int delay = c.value(QString::fromLatin1("delayMs")).toInt(300);
        say(QString::fromLatin1("latemenu: block %1, a plain menu in %2 ms").arg(tb.blockNumber()).arg(delay));
        const QPointer<QWidget> guard(vp);
        later(delay, [this, guard, global] {
            QWidget* popup = QApplication::activePopupWidget();
            say(QString::fromLatin1("latemenu: before ours, popup %1").arg(popup ? popup->objectName() + QLatin1Char(' ') + QString::fromLatin1(popup->metaObject()->className()) : QString::fromLatin1("none")));
            if (guard) {
                auto* menu = new QMenu(guard.data()); // like TeamSpeak's: no tsmedia name
                menu->setAttribute(Qt::WA_DeleteOnClose);
                menu->addAction(QString::fromLatin1("Late item 1"));
                menu->addAction(QString::fromLatin1("Late item 2"));
                menu->popup(global);
            }
            next(500);
        });
        return false;
    }
    if (cmd == QLatin1String("menu.log")) {
        auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        if (!menu) {
            QWidget* popup = QApplication::activePopupWidget();
            say(QString::fromLatin1("menu.log: no menu open (popup %1)").arg(popup ? popup->objectName() + QLatin1Char(' ') + QString::fromLatin1(popup->metaObject()->className()) : QString::fromLatin1("none")));
            return true;
        }
        QStringList items;
        for (QAction* a : menu->actions()) {
            if (a->isSeparator()) {
                items << QString::fromLatin1("---");
                continue;
            }
            items << a->text() + (a->menu() ? QString::fromLatin1(" >") : QString()) + (a->isEnabled() ? QString() : QString::fromLatin1(" (disabled)"))
                         + (a->isCheckable() ? (a->isChecked() ? QString::fromLatin1(" [x]") : QString::fromLatin1(" [ ]")) : QString())
                         + (a->icon().isNull() ? QString() : QString::fromLatin1(" {icon}"));
        }
        say(QString::fromLatin1("menu.log: %1#%2 %3x%4 at %5,%6: %7")
                .arg(QString::fromLatin1(menu->metaObject()->className()), menu->objectName())
                .arg(menu->width())
                .arg(menu->height())
                .arg(menu->x())
                .arg(menu->y())
                .arg(items.join(QString::fromLatin1(" | "))));
        for (QAction* a : menu->actions()) { // submenus, one level
            if (!a->menu())
                continue;
            QStringList sub;
            for (QAction* s : a->menu()->actions())
                sub << (s->isSeparator() ? QString::fromLatin1("---") : s->text());
            say(QString::fromLatin1("menu.log:   > \"%1\": %2").arg(a->text(), sub.join(QString::fromLatin1(" | "))));
        }
        if (!str("name", "").isEmpty())
            say(QString::fromLatin1("menu.log: -> ") + saveGrab(menu, str("name", "")));
        return true;
    }
    if (cmd == QLatin1String("menu.pick")) {
        auto*             menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
        const QJsonArray  path = c.value(QString::fromLatin1("path")).toArray();
        for (int i = 0; menu && i < path.size(); ++i) {
            const QString want   = path.at(i).toString();
            QAction*      chosen = nullptr;
            for (QAction* a : menu->actions()) {
                if (!a->isSeparator() && withoutMnemonic(a->text()).startsWith(want, Qt::CaseInsensitive)) {
                    chosen = a;
                    break;
                }
            }
            if (!chosen) {
                say(QString::fromLatin1("menu.pick: no item \"%1\"").arg(want));
                menu = nullptr;
                break;
            }
            menu->setActiveAction(chosen);
            if (i + 1 < path.size() && chosen->menu()) {
                sendKey(menu, Qt::Key_Right, Qt::NoModifier, QString());
                say(QString::fromLatin1("menu.pick: opened \"%1\" (%2)").arg(chosen->text()).arg(chosen->menu()->isVisible() ? 1 : 0));
                menu = chosen->menu();
                continue;
            }
            say(QString::fromLatin1("menu.pick: \"%1\" enabled %2").arg(chosen->text()).arg(chosen->isEnabled() ? 1 : 0));
            sendKey(menu, Qt::Key_Return, Qt::NoModifier, QString());
        }
        next(700);
        return false;
    }
    if (cmd == QLatin1String("menu.close")) {
        int closed = 0;
        while (QWidget* popup = QApplication::activePopupWidget()) {
            if (++closed > 5)
                break;
            popup->close();
        }
        say(QString::fromLatin1("menu.close: %1 popup(s)").arg(closed));
        next(400);
        return false;
    }
    // 2.7 live: a client's context menu in the visible channel tree (as a right click on its row), e.g. for
    // {"cmd":"menu.pick","path":["Add as Friend"]}; tree.dump logs the tree's rows.
    if (cmd == QLatin1String("tree.menu") || cmd == QLatin1String("tree.dump")) {
        const QString wanted = str("nick", "");
        QWidget*      mw     = m_chat->mainWindow();
        for (QAbstractItemView* v : mw ? mw->findChildren<QAbstractItemView*>() : QList<QAbstractItemView*>()) {
            if (!v->isVisible() || !v->inherits("QTreeView"))
                continue;
            QAbstractItemModel* m = v->model();
            QModelIndex         hit;
            QStringList         rows;
            std::function<void(const QModelIndex&, int)> walk = [&](const QModelIndex& parent, int level) {
                for (int r = 0; m && r < m->rowCount(parent) && rows.size() < 200; ++r) {
                    const QModelIndex i = m->index(r, 0, parent);
                    rows << QString(level, QLatin1Char('>')) + i.data().toString();
                    if (!hit.isValid() && !wanted.isEmpty() && i.data().toString() == wanted)
                        hit = i;
                    walk(i, level + 1);
                }
            };
            walk(QModelIndex(), 0);
            if (cmd == QLatin1String("tree.dump")) {
                say(QString::fromLatin1("tree.dump: ") + rows.join(QString::fromLatin1(" ; ")));
                return true;
            }
            if (!hit.isValid())
                continue;
            v->scrollTo(hit);
            v->setCurrentIndex(hit);
            const QPoint pos = v->visualRect(hit).center();
            QWidget*     vp  = v->viewport();
            sendMouse(vp, QEvent::MouseButtonPress, pos, Qt::RightButton, Qt::RightButton);
            sendMouse(vp, QEvent::MouseButtonRelease, pos, Qt::RightButton, Qt::NoButton);
            QCoreApplication::postEvent(vp, new QContextMenuEvent(QContextMenuEvent::Mouse, pos, vp->mapToGlobal(pos), Qt::NoModifier));
            say(QString::fromLatin1("tree.menu: \"%1\" at %2,%3").arg(wanted).arg(pos.x()).arg(pos.y()));
            next(800);
            return false;
        }
        say(cmd + QString::fromLatin1(": no tree row \"%1\"").arg(wanted));
        return true;
    }
    // 2.7 live: a combo box of a visible window by objectName (e.g. Options > Design's styleSheetComboBox): its items,
    // and with "text" that item chosen as the user does (activated, so the window's own handlers run).
    if (cmd == QLatin1String("combo")) {
        QWidget*   top   = topLevelByObject(str("object", ""));
        QComboBox* combo = top ? top->findChild<QComboBox*>(str("name", "")) : nullptr;
        if (!combo) {
            say(QString::fromLatin1("combo: no %1 in %2").arg(str("name", ""), str("object", "")));
            return true;
        }
        QStringList items;
        for (int i = 0; i < combo->count(); ++i)
            items << combo->itemText(i);
        const QString want = str("text", "");
        const int     at   = want.isEmpty() ? -1 : combo->findText(want);
        if (at >= 0) {
            combo->setCurrentIndex(at);
            emit combo->activated(at);
            emit combo->textActivated(combo->itemText(at));
        }
        say(QString::fromLatin1("combo: %1 [%2] now \"%3\"%4").arg(combo->objectName(), items.join(QLatin1String("; ")), combo->currentText(),
                                                                      !want.isEmpty() && at < 0 ? QString::fromLatin1(" (no item \"%1\")").arg(want) : QString()));
        return true;
    }
    // 2.7 live: a visible top-level window by objectName resized (e.g. the Settings window made narrow), or closed as its
    // title bar's X does (QWidget::close: the window's closeEvent runs).
    if (cmd == QLatin1String("resize") || cmd == QLatin1String("closewin")) {
        QWidget* top = topLevelByObject(str("object", ""));
        if (!top) {
            say(cmd + QString::fromLatin1(": no window %1").arg(str("object", "")));
            return true;
        }
        if (cmd == QLatin1String("resize")) {
            top->resize(c.value(QString::fromLatin1("w")).toInt(top->width()), c.value(QString::fromLatin1("h")).toInt(top->height()));
            say(QString::fromLatin1("resize: %1 now %2x%3 (minimum %4x%5)").arg(top->objectName()).arg(top->width()).arg(top->height())
                    .arg(top->minimumSizeHint().width()).arg(top->minimumSizeHint().height()));
            return true;
        }
        say(QString::fromLatin1("closewin: %1").arg(top->objectName()));
        QMetaObject::invokeMethod(top, "close", Qt::QueuedConnection);
        next(800);
        return false;
    }
    // 2.7 live: the focus chain of a visible window from its focus widget on (nextInFocusChain): each widget that can take
    // Tab focus (focusable, visible, enabled) or "with" a marker for the others, up to "max" entries.
    if (cmd == QLatin1String("focuschain")) {
        QWidget* top = topLevelByObject(str("object", ""));
        QWidget* f   = top ? (top->focusWidget() ? top->focusWidget() : top) : nullptr;
        QStringList out;
        int         left = c.value(QString::fromLatin1("max")).toInt(60);
        for (QWidget* w = f ? f->nextInFocusChain() : nullptr; w && w != f && left > 0; w = w->nextInFocusChain(), --left) {
            const bool tab = (w->focusPolicy() & Qt::TabFocus) == Qt::TabFocus && w->isVisibleTo(top) && w->isEnabled();
            if (!tab && !c.value(QString::fromLatin1("all")).toBool())
                continue;
            QString name = w->accessibleName();
            if (name.isEmpty()) {
                if (auto* button = qobject_cast<QAbstractButton*>(w))
                    name = button->text();
            }
            out << QString::fromLatin1("%1%2%3%4").arg(QString::fromLatin1(w->metaObject()->className()), w->objectName().isEmpty() ? QString() : QLatin1Char('#') + w->objectName(),
                                                       name.isEmpty() ? QString() : QString::fromLatin1(" \"%1\"").arg(name), tab ? QString() : QString::fromLatin1(" (no tab)"));
        }
        say(QString::fromLatin1("focuschain: from %1: %2").arg(f ? QString::fromLatin1(f->metaObject()->className()) : QString::fromLatin1("none"), out.join(QLatin1String(" -> "))));
        return true;
    }
    // 2.7 live: the widget with the keyboard focus (class, objectName, accessible name, text) and whether it shows
    // focus (Qt's own state), for Tab-order checks.
    if (cmd == QLatin1String("focus")) {
        QWidget* f = QApplication::focusWidget();
        QString  text;
        if (auto* button = qobject_cast<QAbstractButton*>(f))
            text = button->text();
        else if (auto* list = qobject_cast<QListWidget*>(f))
            text = list->currentItem() ? list->currentItem()->text() : QString();
        QString page; // 2.7 live: the Settings window's page shown, when the focus is in it
        if (f && f->window()) {
            if (auto* nav = f->window()->findChild<QListWidget*>(QString::fromLatin1("tsmediaSettingsNav")); nav && nav->currentItem())
                page = QString::fromLatin1(", page \"%1\"").arg(nav->currentItem()->text());
        }
        say(QString::fromLatin1("focus: %1#%2 \"%3\" text \"%4\" in %5 (reason-visible %6)%7")
                .arg(f ? QString::fromLatin1(f->metaObject()->className()) : QString::fromLatin1("none"), f ? f->objectName() : QString(),
                     f ? f->accessibleName() : QString(), text, f && f->window() ? f->window()->objectName() : QString())
                .arg(f && f->hasFocus() ? 1 : 0)
                .arg(page));
        return true;
    }
    // 2.7 live: a row of a list in a visible window by its text (e.g. a contact in Tools > Contacts), made current.
    if (cmd == QLatin1String("selectrow")) {
        QWidget* top  = topLevelByObject(str("object", ""));
        bool     done = false;
        for (QAbstractItemView* v : top ? top->findChildren<QAbstractItemView*>() : QList<QAbstractItemView*>()) {
            QAbstractItemModel* m = v->model();
            for (int r = 0; m && r < m->rowCount() && !done; ++r) {
                const QModelIndex i = m->index(r, 0);
                if (i.data().toString().compare(str("text", ""), Qt::CaseInsensitive) == 0) {
                    v->setCurrentIndex(i);
                    done = true;
                }
            }
        }
        say(QString::fromLatin1("selectrow: \"%1\" in %2: %3").arg(str("text", ""), str("object", ""), done ? QString::fromLatin1("selected") : QString::fromLatin1("not found")));
        return true;
    }
    // 2.7: with "from" or "to" (a selection) the F1 driver's input.set answers (selftestformat.cpp).
    if (cmd == QLatin1String("input.set") && !c.contains(QString::fromLatin1("from")) && !c.contains(QString::fromLatin1("to"))) {
        QTextEdit* e = input();
        if (!e) {
            say(QString::fromLatin1("input.set: no chat input"));
            return true;
        }
        e->setFocus(Qt::OtherFocusReason); // first: TeamSpeak takes its placeholder out itself (2.2.1)
        e->clear();
        QTextCursor cursor = e->textCursor();
        cursor.insertText(c.value(QString::fromLatin1("text")).toString());
        e->setTextCursor(cursor);
        say(QString::fromLatin1("input.set: \"%1\"").arg(visible(e->toPlainText())));
        return true;
    }
    if (cmd == QLatin1String("input.log")) {
        QTextEdit* e   = input();
        QWidget*   bar = widgetNamed(QString::fromLatin1("tsmediaReplyBar"));
        say(QString::fromLatin1("input.log: \"%1\" (%2) bar %3%4")
                .arg(e ? visible(e->toPlainText()) : QString::fromLatin1("no input"), e ? QString::fromLatin1(e->metaObject()->className()) : QString())
                .arg(bar ? QString::fromLatin1("shown %1x%2").arg(bar->width()).arg(bar->height()) : QString::fromLatin1("hidden"))
                .arg(bar ? QString::fromLatin1(" ") + describeWidgetTexts(bar) : QString()));
        if (e) { // 2.2.1: the placeholder state, and the text's own colour (TeamSpeak's placeholder grey)
            QTextCursor first(e->document());
            first.setPosition(e->document()->isEmpty() ? 0 : 1);
            say(QString::fromLatin1("input.log: state %1, first character %2").arg(inputState(e), describeFormat(first.charFormat())));
        }
        return true;
    }
    if (cmd == QLatin1String("input.unfocus")) { // 2.2.1
        const QPointer<QTextEdit> e(input());
        if (b)
            b->setFocus(Qt::MouseFocusReason);
        say(QString::fromLatin1("input.unfocus: the focus to %1").arg(b ? QString::fromLatin1("the chat") : QString::fromLatin1("nothing (no visible chat)")));
        later(300, [this, e, inputState] {
            say(QString::fromLatin1("input.unfocus: %1").arg(inputState(e.data())));
            next();
        });
        return false;
    }
    if (cmd == QLatin1String("input.focus")) { // 2.2.1 review: TeamSpeak's own handling, per focus reason
        const QPointer<QTextEdit> e(input());
        if (!e) {
            say(QString::fromLatin1("input.focus: no chat input"));
            return true;
        }
        static const struct {
            const char*     name;
            Qt::FocusReason reason;
        } reasons[] = {{"other", Qt::OtherFocusReason},   {"mouse", Qt::MouseFocusReason},          {"tab", Qt::TabFocusReason},
                       {"backtab", Qt::BacktabFocusReason}, {"active", Qt::ActiveWindowFocusReason}, {"popup", Qt::PopupFocusReason},
                       {"shortcut", Qt::ShortcutFocusReason}};
        const QString   name   = str("reason", "other");
        Qt::FocusReason reason = Qt::OtherFocusReason;
        for (const auto& r : reasons) {
            if (name == QLatin1String(r.name))
                reason = r.reason;
        }
        say(QString::fromLatin1("input.focus: reason %1 (%2), before %3").arg(name).arg(static_cast<int>(reason)).arg(inputState(e.data())));
        if (!e->window()->isActiveWindow())
            e->window()->activateWindow();
        e->setFocus(reason);
        say(QString::fromLatin1("input.focus: now %1").arg(inputState(e.data())));
        later(300, [this, e, inputState] {
            say(QString::fromLatin1("input.focus: 300 ms later %1").arg(inputState(e.data())));
            next();
        });
        return false;
    }
    if (cmd == QLatin1String("input.insert")) { // 2.2.1
        const QPointer<QTextEdit> e(input());
        ChatInputs*               inputs = m_chat->m_emoji ? m_chat->m_emoji->inputs() : nullptr;
        if (!e || !inputs) {
            say(QString::fromLatin1("input.insert: no chat input"));
            return true;
        }
        const QString text = str("text", "");
        say(QString::fromLatin1("input.insert: \"%1\" into %2").arg(visible(text), inputState(e.data())));
        inputs->insert(e.data(), text, c.value(QString::fromLatin1("keep")).toBool());
        say(QString::fromLatin1("input.insert: now %1").arg(inputState(e.data())));
        later(700, [this, e, inputState] {
            say(QString::fromLatin1("input.insert: 700 ms later %1").arg(inputState(e.data())));
            next();
        });
        return false;
    }
    if (cmd == QLatin1String("input.expect")) { // 2.2.1
        QTextEdit*    e    = input();
        const QString want = str("text", "");
        const bool    ok   = e && e->toPlainText() == want;
        say(QString::fromLatin1("input.expect: %1 (want \"%2\", have %3)").arg(ok ? QString::fromLatin1("PASS") : QString::fromLatin1("FAIL"), visible(want), inputState(e)));
        return true;
    }
    if (cmd == QLatin1String("key") || cmd == QLatin1String("type")) {
        QWidget* target = targetOf(str("target", "input"));
        if (!target) {
            say(cmd + QString::fromLatin1(": no target ") + str("target", "input"));
            return true;
        }
        if (cmd == QLatin1String("type")) {
            const QString text = str("text", "");
            for (const QChar ch : text)
                sendKey(target, ch.isLetterOrNumber() ? ch.toUpper().unicode() : 0, Qt::NoModifier, QString(ch));
            say(QString::fromLatin1("type: \"%1\" into %2#%3").arg(text, QString::fromLatin1(target->metaObject()->className()), target->objectName()));
        } else {
            const int key = keyCode(str("key", ""));
            // 2.5 zoom live pass: "shortcut": true offers the key to the application's shortcuts first, as real input
            // does (QTest's path: ShortcutOverride, then QShortcutMap); a key a shortcut took never reaches the target.
            if (c.value(QString::fromLatin1("shortcut")).toBool()
                && qt_sendShortcutOverrideEvent(target, static_cast<ulong>(QDateTime::currentMSecsSinceEpoch()), key, modsOf(), str("text", ""), false, 1)) {
                say(QString::fromLatin1("key: %1 (mods %2) taken by a shortcut").arg(str("key", "")).arg(static_cast<int>(modsOf())));
                next(c.value(QString::fromLatin1("ms")).toInt(500));
                return false;
            }
            sendKey(target, key, modsOf(), str("text", ""));
            say(QString::fromLatin1("key: %1 (mods %2) into %3#%4").arg(str("key", "")).arg(static_cast<int>(modsOf())).arg(QString::fromLatin1(target->metaObject()->className()), target->objectName()));
        }
        next(c.value(QString::fromLatin1("ms")).toInt(500));
        return false;
    }
    if (cmd == QLatin1String("grabwidget")) {
        QWidget* w = widgetNamed(str("object", "tsmedia"));
        for (int i = 0; w && i < c.value(QString::fromLatin1("up")).toInt(0) && w->parentWidget(); ++i)
            w = w->parentWidget();
        say(QString::fromLatin1("grabwidget: %1 -> %2")
                .arg(w ? QString::fromLatin1("%1#%2 %3x%4").arg(QString::fromLatin1(w->metaObject()->className()), w->objectName()).arg(w->width()).arg(w->height()) : QString::fromLatin1("none"),
                     w ? saveGrab(w, str("name", "widget")) : QString()));
        return true;
    }
    if (cmd == QLatin1String("replyline.click")) {
        if (!b) {
            say(QString::fromLatin1("replyline.click: no visible chat"));
            return true;
        }
        const QVector<int> objects = replydoc::objectPositions(b->document());
        const int          nth     = c.value(QString::fromLatin1("nth")).toInt(0);
        if (nth >= objects.size()) {
            say(QString::fromLatin1("replyline.click: %1 reply lines").arg(objects.size()));
            return true;
        }
        const int p = objects.at(objects.size() - 1 - nth);
        ensureShown(b, b->document()->findBlock(p));
        const QTextImageFormat img = charFormatAt(b->document(), p).toImageFormat();
        QRect                  r   = charRect(b, p);
        r.setWidth(qRound(img.width()));
        const QPoint pos    = QPoint(r.left() + qMin(60, r.width() / 2), r.center().y());
        QScrollBar*  bar    = b->verticalScrollBar();
        const int    before = bar->value();
        QWidget*     vp     = b->viewport();
        sendMouse(vp, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
        sendMouse(vp, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
        sendMouse(vp, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
        say(QString::fromLatin1("replyline.click: line at %1 (block %2) clicked at %3,%4; scroll %5")
                .arg(p)
                .arg(b->document()->findBlock(p).blockNumber())
                .arg(pos.x())
                .arg(pos.y())
                .arg(before));
        const QPointer<QTextBrowser> guard(b);
        const QString                name = str("name", "");
        later(c.value(QString::fromLatin1("grabMs")).toInt(650), [this, guard, name, widgetNamed] {
            QWidget* flash = widgetNamed(QString::fromLatin1("tsmediaReplyFlash"));
            say(QString::fromLatin1("replyline.click: flash %1, scroll %2")
                    .arg(flash ? QString::fromLatin1("shown at y %1 h %2").arg(flash->y()).arg(flash->height()) : QString::fromLatin1("none"))
                    .arg(guard ? guard->verticalScrollBar()->value() : -1));
            if (guard && !name.isEmpty())
                say(QString::fromLatin1("replyline.click: -> ") + saveGrab(guard.data(), name));
        });
        later(2200, [this, guard, widgetNamed] {
            say(QString::fromLatin1("replyline.click: after 2.2 s flash %1, scroll %2")
                    .arg(widgetNamed(QString::fromLatin1("tsmediaReplyFlash")) ? QString::fromLatin1("still shown") : QString::fromLatin1("gone"))
                    .arg(guard ? guard->verticalScrollBar()->value() : -1));
            next(0);
        });
        return false;
    }
    if (cmd == QLatin1String("pm")) {
        const anyID      clid = ts3::clientIdByNickname(sch, str("nick", ""));
        const QByteArray text = c.value(QString::fromLatin1("text")).toString().toUtf8();
        const unsigned   err  = clid ? ts3::funcs.requestSendPrivateTextMsg(sch, text.constData(), clid, nullptr) : 1u;
        say(QString::fromLatin1("pm: to %1 (clid %2) error %3").arg(str("nick", "")).arg(clid).arg(err));
        next(800);
        return false;
    }
    if (cmd == QLatin1String("scrollchat")) {
        if (b) {
            m_chat->endLoadHold(b); // 2.7 (R-DEF-1): the live driver is the user (a load hold lets go)
            QScrollBar*   bar = b->verticalScrollBar();
            const QString to  = str("to", "bottom");
            if (c.contains(QString::fromLatin1("block"))) { // part 5: that block's top (plus offset px) at the top of the view
                const QTextBlock tb = b->document()->findBlockByNumber(c.value(QString::fromLatin1("block")).toInt());
                if (tb.isValid())
                    bar->setValue(qRound(b->document()->documentLayout()->blockBoundingRect(tb).top()) + c.value(QString::fromLatin1("offset")).toInt(0));
            } else if (c.contains(QString::fromLatin1("find"))) { // live pass C: the newest block with that text at the top
                const QString part = str("find", "");
                QTextBlock    tb   = b->document()->lastBlock();
                while (tb.isValid() && (part.isEmpty() || !tb.text().contains(part)))
                    tb = tb.previous();
                if (tb.isValid())
                    bar->setValue(qRound(b->document()->documentLayout()->blockBoundingRect(tb).top()) + c.value(QString::fromLatin1("offset")).toInt(0));
                else
                    say(QString::fromLatin1("scrollchat: no block with \"%1\"").arg(part));
            } else {
                bar->setValue(to == QLatin1String("top") ? bar->minimum() : to == QLatin1String("bottom") ? bar->maximum() : to.toInt());
            }
            say(QString::fromLatin1("scrollchat: %1/%2").arg(bar->value()).arg(bar->maximum()));
        }
        next(400);
        return false;
    }
    if (cmd == QLatin1String("chats")) { // 2.7.1: every attached chat's scroll bar (a new or hidden chat's end)
        for (auto it = m_chat->m_views.cbegin(); it != m_chat->m_views.cend(); ++it) {
            const ChatIntegration::View& v  = it.value();
            QTextBrowser*                cb = v.browser;
            if (!cb)
                continue;
            QScrollBar* bar = cb->verticalScrollBar();
            say(QString::fromLatin1("chats: chat %1 visible %2 scroll %3/%4 (end %5) viewport %6x%7 blocks %8 hold %9, cursor %10 of %11")
                    .arg(v.number)
                    .arg(cb->isVisible() ? 1 : 0)
                    .arg(bar->value())
                    .arg(bar->maximum())
                    .arg(ChatIntegration::atBottom(cb) ? 1 : 0)
                    .arg(cb->viewport()->width())
                    .arg(cb->viewport()->height())
                    .arg(cb->document()->blockCount())
                    .arg(v.hold ? (v.hold->active() ? QString::fromLatin1("active") : QString::fromLatin1("ended")) : QString::fromLatin1("none"))
                    .arg(cb->textCursor().position())
                    .arg(cb->document()->characterCount()));
        }
        return true;
    }
    if (cmd == QLatin1String("where")) { // part 5: the reader's place: the scroll bar and the block on top
        if (!b) {
            say(QString::fromLatin1("where: no visible chat"));
            return true;
        }
        QScrollBar*             bar = b->verticalScrollBar();
        const layoutdoc::Anchor a   = layoutdoc::anchorAt(b->document(), bar->value());
        const QTextBlock        tb  = b->document()->findBlockByNumber(a.block);
        say(QString::fromLatin1("where: scroll %1/%2 (at bottom %3), top block %4 visible %5 offset %6 of %7: \"%8\"")
                .arg(bar->value())
                .arg(bar->maximum())
                .arg(bar->value() >= bar->maximum() - 4 ? 1 : 0)
                .arg(a.block)
                .arg(tb.isValid() && tb.isVisible() ? 1 : 0)
                .arg(a.offset)
                .arg(a.height)
                .arg(visible(tb.text().left(90))));
        // 2.5 zoom live pass: sideways scrolling (a preview wider than the chat), the view and the blocks
        QScrollBar* hbar = b->horizontalScrollBar();
        say(QString::fromLatin1("where: hbar max %1 visible %2, viewport %3x%4, document width %5 idealWidth %6, blocks %7")
                .arg(hbar->maximum())
                .arg(hbar->isVisible() ? 1 : 0)
                .arg(b->viewport()->width())
                .arg(b->viewport()->height())
                .arg(b->document()->size().width())
                .arg(b->document()->idealWidth())
                .arg(b->document()->blockCount()));
        // {"cmd":"where","widest":3}: the blocks whose laid-out lines reach farthest right (what makes the chat scroll
        // sideways: a picture of ours or TeamSpeak's own text), with the widest picture in each.
        if (const int top = c.value(QString::fromLatin1("widest")).toInt(0); top > 0) {
            struct Row {
                qreal   right = 0, image = 0;
                int     block = 0;
                QString text, name;
            };
            QVector<Row> rows;
            for (QTextBlock blk = b->document()->begin(); blk.isValid(); blk = blk.next()) {
                const QTextLayout* tl = blk.layout();
                if (!blk.isVisible() || !tl)
                    continue;
                Row row;
                row.block = blk.blockNumber();
                for (int i = 0; i < tl->lineCount(); ++i) {
                    const QTextLine line = tl->lineAt(i);
                    row.right            = qMax(row.right, tl->position().x() + line.x() + line.naturalTextWidth());
                }
                for (auto it = blk.begin(); !it.atEnd(); ++it) {
                    const QTextCharFormat f = it.fragment().charFormat();
                    if (f.isImageFormat() && f.toImageFormat().width() > row.image) {
                        row.image = f.toImageFormat().width();
                        row.name  = f.toImageFormat().name().left(48);
                    }
                }
                row.text = visible(blk.text().left(60));
                rows.append(row);
            }
            std::sort(rows.begin(), rows.end(), [](const Row& x, const Row& y) { return x.right > y.right; });
            for (int i = 0; i < qMin(top, rows.size()); ++i)
                say(QString::fromLatin1("where: widest %1: block %2 right %3, widest picture %4 (%5): \"%6\"")
                        .arg(i + 1)
                        .arg(rows.at(i).block)
                        .arg(rows.at(i).right, 0, 'f', 1)
                        .arg(rows.at(i).image, 0, 'f', 1)
                        .arg(rows.at(i).name, rows.at(i).text));
        }
        return true;
    }
    if (cmd == QLatin1String("react.add")) {
        const QString key  = findKey(str("name", ""));
        auto*         view = b ? m_chat->viewFor(b) : nullptr;
        if (key.isEmpty() || !view || !m_chat->m_reactions) {
            say(QString::fromLatin1("react.add: no entry or chat for ") + str("name", ""));
            return true;
        }
        m_chat->ensurePositions(*view);
        const QVector<int> positions = view->positionsByKey.value(key);
        if (positions.isEmpty()) {
            say(QString::fromLatin1("react.add: no preview of ") + str("name", ""));
            return true;
        }
        ensureShown(b, b->document()->findBlock(positions.first()));
        const QPointer<QTextBrowser> chat(b);
        const auto picture = [this, chat, key]() -> QRectF {
            auto* v = chat ? m_chat->viewFor(chat.data()) : nullptr;
            if (!v || !m_chat->m_reactions)
                return {};
            m_chat->ensurePositions(*v);
            const QVector<int> at = v->positionsByKey.value(key);
            if (at.isEmpty())
                return {};
            return m_chat->m_reactions->pictureRect(chat.data(), key, m_chat->previewRect(chat.data(), at.first(), QSizeF(v->formatSizes.value(key))));
        };
        QWidget* vp = b->viewport();
        sendMouse(vp, QEvent::MouseMove, picture().center().toPoint(), Qt::NoButton, Qt::NoButton);
        const QPointer<QTextBrowser> guard(b);
        later(500, [this, guard, picture, vp] {
            if (!guard) {
                next(0);
                return;
            }
            const QRectF       pic    = picture();
            const PreviewScale scale  = m_chat->scaleOf(guard.data()); // 2.5 zoom: the row is laid out in du
            const QPoint       button = scale.toLogical(rx::addButtonRect(scale.toDu(pic.size()))).translated(pic.topLeft()).center().toPoint();
            sendMouse(vp, QEvent::MouseMove, button, Qt::NoButton, Qt::NoButton);
            sendMouse(vp, QEvent::MouseButtonPress, button, Qt::LeftButton, Qt::LeftButton);
            sendMouse(vp, QEvent::MouseButtonRelease, button, Qt::LeftButton, Qt::NoButton);
            QWidget* popup = QApplication::activePopupWidget();
            say(QString::fromLatin1("react.add: add button at %1,%2 clicked; popup %3").arg(button.x()).arg(button.y()).arg(popup ? popup->objectName() : QString::fromLatin1("none")));
            next(700);
        });
        return false;
    }
    if (cmd == QLatin1String("react.row")) { // a pill (pill: its index in the row) or the add pill (add: true) under a preview
        const QString key  = findKey(str("name", ""));
        auto*         view = b ? m_chat->viewFor(b) : nullptr;
        ChatReactions* rx  = m_chat->m_reactions;
        if (key.isEmpty() || !view || !rx) {
            say(QString::fromLatin1("react.row: no entry or chat for ") + str("name", ""));
            return true;
        }
        m_chat->ensurePositions(*view);
        const QVector<int> positions = view->positionsByKey.value(key);
        if (positions.isEmpty()) {
            say(QString::fromLatin1("react.row: no preview of ") + str("name", ""));
            return true;
        }
        ensureShown(b, b->document()->findBlock(positions.first()));
        const QRectF object   = m_chat->previewRect(b, positions.first(), QSizeF(view->formatSizes.value(key)));
        const auto   geometry = rx->m_geometry.value(b).value(key);
        if (geometry.row.isEmpty()) {
            say(QString::fromLatin1("react.row: %1 has no reaction row").arg(str("name", "")));
            return true;
        }
        const int    pill = c.value(QString::fromLatin1("pill")).toInt(-1);
        const QRectF zone = pill >= 0 && pill < geometry.row.pills.size() ? geometry.row.pills.at(pill) : geometry.row.addPill;
        const QPoint at   = (object.topLeft() + (QPointF(0, geometry.picture.height()) + zone.center()) * m_chat->scaleOf(b).s()).toPoint(); // 2.5 zoom: du
        QWidget*     vp   = b->viewport();
        sendMouse(vp, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
        sendMouse(vp, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
        sendMouse(vp, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
        QWidget* popup = QApplication::activePopupWidget();
        say(QString::fromLatin1("react.row: %1 of %2 pills clicked at %3,%4; popup %5")
                .arg(pill >= 0 ? QString::fromLatin1("pill %1").arg(pill) : QString::fromLatin1("add pill"))
                .arg(geometry.row.pills.size())
                .arg(at.x())
                .arg(at.y())
                .arg(popup ? popup->objectName() : QString::fromLatin1("none")));
        next(900);
        return false;
    }
    if (cmd == QLatin1String("voicefake")) { // a voice message from generated sound: voice_fake.txt first, then /tsmedia voice
        QFile fake(ts3::dataDir() + QString::fromLatin1("/voice_fake.txt"));
        if (!fake.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            say(QString::fromLatin1("voicefake: can't write voice_fake.txt; not recording"));
            return true;
        }
        fake.write(str("spec", "4000;send").toUtf8());
        fake.close();
        say(QString::fromLatin1("voicefake: ") + str("spec", "4000;send"));
        ts3plugin_processCommand(sch, "voice");
        next(1000);
        return false;
    }
    if (cmd == QLatin1String("quitin")) { // TeamSpeak's Quit action in ms (the script goes on meanwhile)
        const int ms = c.value(QString::fromLatin1("ms")).toInt(500);
        say(QString::fromLatin1("quitin: %1 ms").arg(ms));
        later(ms, [this] {
            QAction* quit = nullptr;
            if (QWidget* mw = m_chat ? m_chat->mainWindow() : nullptr) {
                for (QAction* a : mw->findChildren<QAction*>()) {
                    if (a->shortcut() == QKeySequence(QString::fromLatin1("Ctrl+Q")))
                        quit = a;
                }
            }
            QWidget* popup = QApplication::activePopupWidget();
            say(QString::fromLatin1("quitin: now, popup %1").arg(popup ? popup->objectName() : QString::fromLatin1("none")));
            if (quit)
                QMetaObject::invokeMethod(quit, "trigger", Qt::QueuedConnection);
        });
        return true;
    }
    if (cmd == QLatin1String("hotkey")) { // as TeamSpeak calls it for a bound hotkey
        const QByteArray keyword = str("keyword", "tsmedia_reply").toLatin1();
        say(QString::fromLatin1("hotkey: ") + QString::fromLatin1(keyword));
        ts3plugin_onHotkeyEvent(keyword.constData());
        next(900);
        return false;
    }
    if (cmd == QLatin1String("selectmsg")) { // selects the text of the nth newest message containing find in the visible chat
        const QTextBlock tb = b ? findMessage(b) : QTextBlock();
        if (!tb.isValid()) {
            say(QString::fromLatin1("selectmsg: no message with \"%1\"").arg(str("find", "")));
            return true;
        }
        const replydoc::Message m = replydoc::parseBlock(tb);
        QTextCursor             cursor(b->document());
        cursor.setPosition(c.value(QString::fromLatin1("whole")).toBool() ? tb.position() : m.textStart);
        cursor.setPosition(tb.position() + tb.length() - 1, QTextCursor::KeepAnchor);
        b->setTextCursor(cursor);
        say(QString::fromLatin1("selectmsg: block %1, %2 characters").arg(tb.blockNumber()).arg(cursor.selectionEnd() - cursor.selectionStart()));
        return true;
    }
    if (cmd == QLatin1String("clickobj")) { // a visible button by objectName (prefix), e.g. the input's emoji button
        auto* button = qobject_cast<QAbstractButton*>(widgetNamed(str("object", "")));
        say(QString::fromLatin1("clickobj: %1").arg(button ? button->objectName() + QString::fromLatin1(" clicked") : QString::fromLatin1("no button ") + str("object", "")));
        if (button)
            button->click();
        next(900);
        return false;
    }
    if (cmd == QLatin1String("reactpicker")) {
        QWidget* picker = topLevelByObject(QString::fromLatin1("tsmediaReactionPicker"));
        if (!picker) {
            say(QString::fromLatin1("reactpicker: none open"));
            return true;
        }
        QList<QAbstractButton*> buttons = picker->findChildren<QAbstractButton*>();
        std::sort(buttons.begin(), buttons.end(), [](QAbstractButton* x, QAbstractButton* y) { return x->x() < y->x(); });
        QStringList names;
        for (QAbstractButton* button : buttons)
            names << button->toolTip() + (button->isChecked() ? QString::fromLatin1("*") : QString());
        say(QString::fromLatin1("reactpicker: %1 buttons [%2]").arg(buttons.size()).arg(names.join(QString::fromLatin1(", "))));
        if (!str("grab", "").isEmpty())
            say(QString::fromLatin1("reactpicker: -> ") + saveGrab(picker, str("grab", "")));
        QAbstractButton* chosen = nullptr;
        if (c.value(QString::fromLatin1("more")).toBool() && !buttons.isEmpty())
            chosen = buttons.last();
        else if (c.contains(QString::fromLatin1("index")) && c.value(QString::fromLatin1("index")).toInt() < buttons.size())
            chosen = buttons.at(c.value(QString::fromLatin1("index")).toInt());
        if (chosen) {
            say(QString::fromLatin1("reactpicker: click \"%1\"").arg(chosen->toolTip()));
            chosen->click();
        }
        next(900);
        return false;
    }
    if (cmd == QLatin1String("emojis")) {
        if (!b) {
            say(QString::fromLatin1("emojis: no visible chat"));
            return true;
        }
        QTextDocument* doc   = b->document();
        int            jumbo = 0, emoticons = 0, hd = 0;
        for (QTextBlock tb = doc->begin(); tb.isValid(); tb = tb.next()) {
            for (auto it = tb.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat f = it.fragment().charFormat();
                if (emojiformat::isHd(f)) {
                    hd += it.fragment().length();
                    jumbo += f.boolProperty(emojiformat::kJumbo) ? it.fragment().length() : 0;
                    emoticons += emojiformat::emoticonName(f).isEmpty() ? 0 : it.fragment().length();
                } else if (f.isImageFormat() && f.toImageFormat().name().startsWith(QLatin1String("emoticons:"))) {
                    say(QString::fromLatin1("emojis: TeamSpeak emoticon left in block %1: %2").arg(tb.blockNumber()).arg(f.toImageFormat().name()));
                }
            }
        }
        say(QString::fromLatin1("emojis: %1 HD (ChatEmoji count %2), %3 jumbo, %4 from TeamSpeak emoticons").arg(hd).arg(ChatEmoji::countEmoji(doc)).arg(jumbo).arg(emoticons));
        return true;
    }
    if (cmd == QLatin1String("setemoji")) {
        Settings& s = Settings::instance();
        if (c.contains(QString::fromLatin1("hdEmoji")))
            s.hdEmoji = c.value(QString::fromLatin1("hdEmoji")).toBool();
        if (c.contains(QString::fromLatin1("jumboEmoji")))
            s.jumboEmoji = c.value(QString::fromLatin1("jumboEmoji")).toBool();
        if (c.contains(QString::fromLatin1("emojiButton")))
            s.emojiButton = c.value(QString::fromLatin1("emojiButton")).toBool();
        s.save();
        m_chat->refreshAll();
        say(QString::fromLatin1("setemoji: hd %1 jumbo %2 button %3").arg(s.hdEmoji).arg(s.jumboEmoji).arg(s.emojiButton));
        next(1500);
        return false;
    }
    *handled = false;
    return true;
}

// ============================================================================================
// Part 4: the chat redesign
//   {"cmd":"layout","mode":"cozy"|"compact"|"classic"|0..2,"group":true,"actions":true,"grab":"name"}
//   {"cmd":"layoutinfo"}                      the visible chat's layout state (and the bar's)
//   {"cmd":"hover","find":"text","nth":0,"at":"body"|"link"|"reply"|"nick"|"media"|"chip"|"leave",
//    "press":true (a left click there),"click":"react"|"reply"|"copy"|"more" (the bar's button),"tip":true,"grab":"name"}
//   {"cmd":"emojibtn","action":"info"|"hover"|"leave"|"press"|"click"|"space"|"close"|"hide"|"show","grab":"name"}
// Part 5 (2.2.1 microphone button and voice messages):
//   {"cmd":"micbtn","action":"info"|"hover"|"leave"|"tip"|"click"|"press"|"move"|"release"|"up",
//    "dx":0,"dy":0,"fake":"<spec>","grab":"name"}
//                                             the visible input's microphone button: its state (and the hold's),
//                                             tool tip and place, the strip above the input, and every button
//                                             around the input (one smiley: TeamSpeak's).
//                                             click: a left press and release on its icon at once (a tap while
//                                             it is Ready: nothing is recorded, the strip shows the hint; stop
//                                             and send while the window records).
//                                             Hold to record: press (at the icon's centre plus dx, dy), move
//                                             (the held pointer to centre plus dx, dy: beyond 72 px is the
//                                             cancel zone), release (there: sends, or cancels in the zone), up
//                                             (the hold's button counts as let go without a release: lost,
//                                             kept in the window after about 120 ms). From press to release or
//                                             up the recorder's check of the physical mouse button reads the
//                                             driver's hold instead (setPointerHeldForTests). Esc while held:
//                                             {"cmd":"key","key":"Escape"}.
//                                             A click or press that would start recording writes voice_fake.txt
//                                             first (fake, default "600000": generated sound, never the
//                                             microphone), and removes it again if nothing started.
//   {"cmd":"voicestate"}                      the recorder: phase, the hold and the strip, the window's view and
//                                             texts, MicGuard, our vars
//   {"cmd":"disconnect","reconnectMs":6000,"probeMs":[1500,4000],"clickMicMs":2500}
//                                             stops this tab's connection and connects it again in the same tab
//                                             (0: stays disconnected for 20 s at most, then the script ends); the
//                                             mic button and the microphone flags are logged at probeMs and after.
//                                             clickMicMs: a click on the mic while recording (the window's: stop
//                                             and send; a hold's: its release, as micbtn release)
// ============================================================================================

bool SelfTest::runPart4(const QString& cmd, const QJsonObject& c, bool* handled)
{
    *handled          = true;
    const auto   str  = [&c](const char* key, const char* fallback) { return c.value(QString::fromLatin1(key)).toString(QString::fromLatin1(fallback)); };
    QTextBrowser* b   = m_chat->visibleChatBrowser();
    ChatLayout*   lay = m_chat->layout();
    const auto findMessage = [&c, &str](QTextBrowser* browser) -> QTextBlock {
        const QString find = str("find", "");
        int           nth  = c.value(QString::fromLatin1("nth")).toInt(0);
        for (QTextBlock tb = browser->document()->lastBlock(); tb.isValid(); tb = tb.previous()) {
            if (!tb.isVisible())
                continue;
            const replydoc::Message m = replydoc::parseBlock(tb);
            if (m.block < 0)
                continue;
            if (!find.isEmpty() && !(m.text + QLatin1Char(' ') + m.mediaLabel).contains(find, Qt::CaseInsensitive))
                continue;
            if (nth-- > 0)
                continue;
            return tb;
        }
        return QTextBlock();
    };
    const auto grabLater = [this, &c, &str](QWidget* w, int ms) {
        const QString        name = str("grab", "");
        const QPointer<QWidget> guard(w);
        if (name.isEmpty() || !w) {
            next(ms);
            return;
        }
        later(ms, [this, guard, name] {
            if (guard)
                say(QString::fromLatin1("grab: -> ") + saveGrab(guard.data(), name));
            next(0);
        });
        Q_UNUSED(c);
    };

    if (cmd == QLatin1String("layout")) {
        Settings&        s    = Settings::instance();
        const QJsonValue mode = c.value(QString::fromLatin1("mode"));
        if (mode.isString()) {
            const QString m = mode.toString();
            s.chatLayout    = m == QLatin1String("classic") ? 0 : m == QLatin1String("compact") ? 2 : 1;
        } else if (mode.isDouble()) {
            s.chatLayout = qBound(Settings::chatLayoutRange.min, mode.toInt(), Settings::chatLayoutRange.max);
        }
        if (c.contains(QString::fromLatin1("group")))
            s.chatGroupMessages = c.value(QString::fromLatin1("group")).toBool();
        if (c.contains(QString::fromLatin1("actions")))
            s.chatHoverActions = c.value(QString::fromLatin1("actions")).toBool();
        s.save();
        QElapsedTimer clock;
        clock.start();
        m_chat->refreshAll();
        if (b && lay)
            lay->processNow(b);
        say(QString::fromLatin1("layout: mode %1 group %2 actions %3 in %4 ms; %5")
                .arg(s.chatLayout)
                .arg(s.chatGroupMessages)
                .arg(s.chatHoverActions)
                .arg(clock.elapsed())
                .arg(b && lay ? lay->describe(b) : QString::fromLatin1("no visible chat")));
        grabLater(b ? b->viewport() : nullptr, c.value(QString::fromLatin1("ms")).toInt(600));
        return false;
    }
    if (cmd == QLatin1String("layoutinfo")) {
        if (!b || !lay) {
            say(QString::fromLatin1("layoutinfo: no visible chat"));
            return true;
        }
        ActionBar* bar = lay->bar();
        say(QString::fromLatin1("layoutinfo: %1; overlay %2; bar %3")
                .arg(lay->describe(b))
                .arg(lay->overlayMode(b) ? 1 : 0)
                .arg(bar && bar->isVisible() ? QString::fromLatin1("shown at %1,%2 %3x%4").arg(bar->x()).arg(bar->y()).arg(bar->width()).arg(bar->height()) : QString::fromLatin1("hidden")));
        return true;
    }
    if (cmd == QLatin1String("hover")) {
        if (!b || !lay) {
            say(QString::fromLatin1("hover: no visible chat"));
            return true;
        }
        QWidget*      vp = b->viewport();
        const QString at = str("at", "body");
        if (at == QLatin1String("leave")) {
            QEvent leave(QEvent::Leave);
            QApplication::sendEvent(vp, &leave);
            say(QString::fromLatin1("hover: left the chat; bar %1").arg(lay->bar() && lay->bar()->isVisible() ? QString::fromLatin1("still shown") : QString::fromLatin1("hidden")));
            grabLater(vp, 300);
            return false;
        }
        QTextBlock tb = findMessage(b);
        if (at == QLatin1String("chip")) { // a system row: the newest block whose text has find
            tb = QTextBlock();
            for (QTextBlock x = b->document()->lastBlock(); x.isValid() && !tb.isValid(); x = x.previous()) {
                if (x.isVisible() && !layoutdoc::chipsOf(x).isEmpty() && layoutdoc::eventText(x).contains(str("find", ""), Qt::CaseInsensitive))
                    tb = x;
            }
        }
        if (!tb.isValid()) {
            say(QString::fromLatin1("hover: no message with \"%1\"").arg(str("find", "")));
            return true;
        }
        ensureShown(b, tb);
        const int                n      = tb.blockNumber();
        const layoutformat::Lead lead   = layoutformat::leadOf(tb);
        const int                indent = lay->indentFor(b);
        QPoint                   pos;
        if (at == QLatin1String("link")) {
            for (auto it = tb.begin(); !it.atEnd() && pos.isNull(); ++it) {
                const QTextFragment f = it.fragment();
                if (f.isValid() && f.position() >= lead.bodyStart && f.charFormat().isAnchor() && !f.charFormat().isImageFormat()
                    && f.charFormat().anchorHref().startsWith(QLatin1String("http"), Qt::CaseInsensitive))
                    pos = charRect(b, f.position() + qMin(3, f.length() - 1)).center();
            }
        } else if (at == QLatin1String("reply") || at == QLatin1String("nick")) {
            if (!lead.styled || lead.kind != layoutformat::Head) {
                say(QString::fromLatin1("hover: block %1 has no Cozy head").arg(n));
                return true;
            }
            const QRect r = charRect(b, lead.object); // the head picture's line
            pos           = at == QLatin1String("reply") ? QPoint(r.left() + indent + 40, r.top() + 9) : QPoint(r.left() + indent + 8, r.bottom() - 10);
        } else if (at == QLatin1String("media")) {
            const QVector<QRectF> media = m_chat->mediaRectsIn(b, n);
            if (!media.isEmpty())
                pos = media.first().center().toPoint();
        } else if (at == QLatin1String("chip")) { // P2: a run's chip ("+N more events" / "Show fewer") on that row
            const QVector<layoutdoc::ChipRef> chips = layoutdoc::chipsOf(tb);
            if (!chips.isEmpty())
                pos = charRect(b, chips.last().position).center() + QPoint(4, 0);
        } else {
            lay->hoverBlock(b, n, &pos);
        }
        if (pos.isNull()) {
            say(QString::fromLatin1("hover: nothing (%1) to point at in block %2").arg(at).arg(n));
            return true;
        }
        sendMouse(vp, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
        if (c.value(QString::fromLatin1("press")).toBool()) { // a left click there (a reply row, a chip)
            sendMouse(vp, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
            sendMouse(vp, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
        }
        ActionBar*  bar   = lay->bar();
        QStringList shown;
        for (int i = 0; bar && i < 4; ++i) {
            if (QAbstractButton* button = bar->button(i)) {
                if (!button->isHidden())
                    shown << button->toolTip();
            }
        }
        say(QString::fromLatin1("hover: %1 of block %2 at %3,%4 (head kind %5); cursor %6; bar %7 [%8]")
                .arg(at)
                .arg(n)
                .arg(pos.x())
                .arg(pos.y())
                .arg(static_cast<int>(lead.kind))
                .arg(vp->cursor().shape())
                .arg(bar && bar->isVisible() ? QString::fromLatin1("at %1,%2").arg(bar->x()).arg(bar->y()) : QString::fromLatin1("hidden"))
                .arg(shown.join(QString::fromLatin1(", "))));
        if (c.value(QString::fromLatin1("tip")).toBool()) {
            QHelpEvent tip(QEvent::ToolTip, pos, vp->mapToGlobal(pos));
            QApplication::sendEvent(vp, &tip);
            say(QString::fromLatin1("hover: tool tip \"%1\"").arg(QToolTip::text()));
        }
        const QString click = str("click", "");
        if (!click.isEmpty()) {
            const int action = click == QLatin1String("react") ? ActionBar::React
                               : click == QLatin1String("reply") ? ActionBar::Reply
                               : click == QLatin1String("copy")  ? ActionBar::Copy
                                                                 : ActionBar::More;
            QAbstractButton* button = bar && bar->isVisible() ? bar->button(action) : nullptr;
            if (!button || button->isHidden()) {
                say(QString::fromLatin1("hover: no %1 button on the bar").arg(click));
            } else {
                QApplication::clipboard()->clear();
                button->click();
                say(QString::fromLatin1("hover: clicked %1").arg(click));
                later(700, [this] {
                    QWidget* popup = QApplication::activePopupWidget();
                    say(QString::fromLatin1("hover: after the click: clipboard \"%1\", popup %2")
                            .arg(visible(QApplication::clipboard()->text().left(200)), popup ? QString::fromLatin1(popup->metaObject()->className()) + QLatin1Char('#') + popup->objectName() : QString::fromLatin1("none")));
                });
            }
        }
        grabLater(vp, c.value(QString::fromLatin1("ms")).toInt(click.isEmpty() ? 300 : 1200));
        return false;
    }
    if (cmd == QLatin1String("emojibtn")) {
        EmojiInput* ei   = m_chat->emoji() ? m_chat->emoji()->input() : nullptr;
        QTextEdit*  edit = nullptr;
        for (const QPointer<QWidget>& w : m_chat->m_inputs) {
            if (w && w->isVisible() && qobject_cast<QTextEdit*>(w.data()))
                edit = qobject_cast<QTextEdit*>(w.data());
        }
        if (!ei || !edit) {
            say(QString::fromLatin1("emojibtn: no chat input"));
            return true;
        }
        QAbstractButton* taken    = ei->takenButton(edit);
        QAbstractButton* fallback = ei->fallbackButton(edit);
        QAbstractButton* found    = EmojiInput::findTeamSpeakButton(edit);
        QAbstractButton* button   = taken ? taken : found;
        const QString    action   = str("action", "info");
        const auto       displays = [] {
            int n = 0;
            for (QWidget* w : QApplication::topLevelWidgets())
                n += w->isVisible() && w->inherits("EmoticonsDisplay") ? 1 : 0;
            return n;
        };
        say(QString::fromLatin1("emojibtn: %1").arg(ei->describe()));
        if (action == QLatin1String("hover") && button) {
            button->setAttribute(Qt::WA_UnderMouse, true);
            QEvent enter(QEvent::Enter);
            QApplication::sendEvent(button, &enter);
            button->update();
        } else if (action == QLatin1String("leave") && button) {
            button->setAttribute(Qt::WA_UnderMouse, false);
            QEvent leave(QEvent::Leave);
            QApplication::sendEvent(button, &leave);
            button->update();
        } else if (action == QLatin1String("press") && button) {
            sendMouse(button, QEvent::MouseButtonPress, button->rect().center(), Qt::LeftButton, Qt::LeftButton);
            const QPointer<QAbstractButton> guard(button);
            later(1500, [guard] { // let go outside: nothing opens
                if (guard)
                    sendMouse(guard.data(), QEvent::MouseButtonRelease, QPoint(-40, -40), Qt::LeftButton, Qt::NoButton);
            });
        } else if (action == QLatin1String("click") && button) {
            sendMouse(button, QEvent::MouseButtonPress, button->rect().center(), Qt::LeftButton, Qt::LeftButton);
            sendMouse(button, QEvent::MouseButtonRelease, button->rect().center(), Qt::LeftButton, Qt::NoButton);
        } else if (action == QLatin1String("space") && button) {
            button->setFocus(Qt::TabFocusReason);
            QKeyEvent press(QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, QString::fromLatin1(" "));
            QApplication::sendEvent(button, &press);
            QKeyEvent release(QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, QString::fromLatin1(" "));
            QApplication::sendEvent(button, &release);
        } else if (action == QLatin1String("close")) {
            if (QWidget* popup = QApplication::activePopupWidget())
                popup->close();
        } else if (action == QLatin1String("hide") && button) {
            button->hide(); // as TeamSpeak's emoticon option would (test only; "show" gives it back)
        } else if (action == QLatin1String("show") && button) {
            button->show();
        }
        const QPointer<QTextEdit> guardEdit(edit);
        later(500, [this, ei, guardEdit, displays] {
            if (!m_chat || !guardEdit)
                return;
            say(QString::fromLatin1("emojibtn: after: taken %1, fallback %2, picker %3, EmoticonsDisplay shown %4, tool tip \"%5\"")
                    .arg(ei->takenButton(guardEdit.data()) ? 1 : 0)
                    .arg(ei->fallbackButton(guardEdit.data()) ? 1 : 0)
                    .arg(ei->pickerOpen() ? 1 : 0)
                    .arg(displays())
                    .arg(ei->takenButton(guardEdit.data()) ? ei->takenButton(guardEdit.data())->toolTip() : QString()));
        });
        Q_UNUSED(fallback);
        QWidget* area = button ? button->parentWidget() : edit->parentWidget();
        grabLater(area, c.value(QString::fromLatin1("ms")).toInt(900));
        return false;
    }

    // ---- part 5: the microphone button and voice messages -------------------------------------------
    const auto visibleInput = [this]() -> QTextEdit* {
        for (const QPointer<QWidget>& w : m_chat->m_inputs) {
            if (w && w->isVisible() && qobject_cast<QTextEdit*>(w.data()))
                return qobject_cast<QTextEdit*>(w.data());
        }
        return nullptr;
    };
    const QPointer<ChatIntegration> chat = m_chat;
    const auto phaseName = [chat]() -> QString {
        VoiceController* voice = chat ? chat->voice() : nullptr;
        if (!voice)
            return QString::fromLatin1("no controller");
        static const char* names[] = {"Idle", "Starting", "Recording", "Saving", "TooShort", "Error"};
        return QString::fromLatin1(names[static_cast<int>(voice->phase())]);
    };
    const auto micState = [chat, phaseName](QTextEdit* edit) -> QString {
        MicButton* mic = edit ? MicButton::of(edit) : nullptr;
        if (!mic)
            return QString::fromLatin1("no mic button (input %1); phase %2").arg(edit ? 1 : 0).arg(phaseName());
        static const char* modes[] = {"Ready", "Unavailable", "Holding", "Recording", "Busy"}; // MicButton::Mode
        const QRect icon = mic->iconRect().translated(mic->pos());
        return QString::fromLatin1("mic %1 enabled %2 visible %3 tip \"%4\" reason \"%5\" a11y \"%6\"/\"%7\" pulse %8 cursor %9; "
                                   "at %10,%11 %12x%13 icon %14,%15 in input %16x%17 (viewport right %18); shared %19; phase %20")
            .arg(QString::fromLatin1(modes[static_cast<int>(mic->state().mode)]))
            .arg(mic->isEnabled() ? 1 : 0)
            .arg(mic->isVisible() ? 1 : 0)
            .arg(mic->toolTip(), mic->state().reason, mic->accessibleName(), mic->accessibleDescription())
            .arg(mic->pulsing() ? 1 : 0)
            .arg(mic->cursor().shape())
            .arg(mic->x())
            .arg(mic->y())
            .arg(mic->width())
            .arg(mic->height())
            .arg(icon.x())
            .arg(icon.y())
            .arg(edit->width())
            .arg(edit->height())
            .arg(edit->viewport()->geometry().right())
            .arg(QString::fromLatin1(modes[static_cast<int>(MicButton::sharedState().mode)]))
            .arg(phaseName())
            + QString::fromLatin1("; hold %1 cancelZone %2 down %3 cancel %4")
                  .arg(mic->holding() ? 1 : 0)
                  .arg(mic->inCancelZone() ? 1 : 0)
                  .arg(mic->isDown() ? 1 : 0)
                  .arg(mic->state().cancel ? 1 : 0);
    };
    // The strip above the input while the button is held (and its notice afterwards).
    const auto stripState = [chat]() -> QString {
        VoiceController* voice = chat ? chat->voice() : nullptr;
        HoldStrip*       strip = voice ? voice->strip() : nullptr;
        if (!strip)
            return QString::fromLatin1("no strip");
        static const char*     modes[] = {"Recording", "Cancel", "Saving", "Notice"}; // HoldStrip::Mode
        const HoldStrip::View& v       = strip->view();
        QWidget*               owner   = strip->parentWidget();
        QWidget*               input   = strip->input();
        const QRect            in      = input && owner ? QRect(input->mapTo(owner, QPoint(0, 0)), input->size()) : QRect();
        return QString::fromLatin1("strip visible %1 mode %2 time %3 ms warning %4 line \"%5\" at %6,%7 %8x%9 (input at %10,%11 %12 wide, visible %13) "
                                   "parent %14#%15 on top %16 quitOnClose %17")
            .arg(strip->isVisible() ? 1 : 0)
            .arg(QString::fromLatin1(modes[static_cast<int>(v.mode)]))
            .arg(v.timeMs)
            .arg(v.timeWarning ? 1 : 0)
            .arg(HoldStrip::line(v))
            .arg(strip->x())
            .arg(strip->y())
            .arg(strip->width())
            .arg(strip->height())
            .arg(in.x())
            .arg(in.y())
            .arg(in.width())
            .arg(input && input->isVisible() ? 1 : 0)
            .arg(owner ? QString::fromLatin1(owner->metaObject()->className()) : QString::fromLatin1("none"), owner ? owner->objectName() : QString())
            .arg(owner && !owner->children().isEmpty() && owner->children().last() == strip ? 1 : 0)
            .arg(strip->testAttribute(Qt::WA_QuitOnClose) ? 1 : 0);
    };
    // Every visible button in the input's row (the input's parent): one smiley (TeamSpeak's) and our mic.
    const auto rowButtons = [](QTextEdit* edit) -> QString {
        QWidget* row = edit ? edit->parentWidget() : nullptr;
        if (!row)
            return QString::fromLatin1("no row");
        QStringList out;
        for (QAbstractButton* b : row->findChildren<QAbstractButton*>()) {
            if (!b->isVisible())
                continue;
            const QPoint at = b->mapTo(row, QPoint(0, 0));
            out << QString::fromLatin1("%1#%2 %3,%4 %5x%6 tip \"%7\"")
                       .arg(QString::fromLatin1(b->metaObject()->className()), b->objectName())
                       .arg(at.x())
                       .arg(at.y())
                       .arg(b->width())
                       .arg(b->height())
                       .arg(b->toolTip().left(80));
        }
        const QPoint inputAt = edit->mapTo(row, QPoint(0, 0));
        return QString::fromLatin1("row %1#%2 %3x%4, input at %5,%6 %7x%8: %9 visible buttons [%10]")
            .arg(QString::fromLatin1(row->metaObject()->className()), row->objectName())
            .arg(row->width())
            .arg(row->height())
            .arg(inputAt.x())
            .arg(inputAt.y())
            .arg(edit->width())
            .arg(edit->height())
            .arg(out.size())
            .arg(out.join(QString::fromLatin1("; ")));
    };
    const auto flags = [](uint64 sch) -> QString {
        int muted = -1, deact = -1, hw = -1;
        const unsigned e = ts3::funcs.getClientSelfVariableAsInt(sch, CLIENT_INPUT_MUTED, &muted);
        ts3::funcs.getClientSelfVariableAsInt(sch, CLIENT_INPUT_DEACTIVATED, &deact);
        ts3::funcs.getClientSelfVariableAsInt(sch, CLIENT_INPUT_HARDWARE, &hw);
        return QString::fromLatin1("sch %1 connected %2: input_muted %3 input_deactivated %4 input_hardware %5 (error %6)")
            .arg(sch)
            .arg(ts3::isConnected(sch) ? 1 : 0)
            .arg(muted)
            .arg(deact)
            .arg(hw)
            .arg(e);
    };
    const auto voiceState = [chat, phaseName, stripState]() -> QString {
        VoiceController* voice = chat ? chat->voice() : nullptr;
        if (!voice)
            return QString::fromLatin1("no controller");
        VoicePanel* panel = voice->panel();
        QString     out   = QString::fromLatin1("phase %1 holding %2; %3").arg(phaseName()).arg(voice->holding() ? 1 : 0).arg(stripState());
        if (panel) {
            static const char* modes[] = {"Starting", "Recording", "Saving", "TooShort", "Error"};
            const VoicePanel::View& v  = panel->view();
            out += QString::fromLatin1("; window visible %1 active %2 %3x%4 mode %5 time %6 ms warning %7 confirm %8 sendingShown %9 sending %10 "
                                       "target \"%11\" hints [%12] error \"%13\" / \"%14\" fix %15 \"%16\"; texts: %17")
                       .arg(panel->isVisible() ? 1 : 0)
                       .arg(panel->isActiveWindow() ? 1 : 0)
                       .arg(panel->width())
                       .arg(panel->height())
                       .arg(QString::fromLatin1(modes[static_cast<int>(v.mode)]))
                       .arg(v.timeMs)
                       .arg(v.timeWarning ? 1 : 0)
                       .arg(v.confirmDiscard ? 1 : 0)
                       .arg(v.sendingShown ? 1 : 0)
                       .arg(v.sending ? 1 : 0)
                       .arg(v.target, v.hints.join(QString::fromLatin1(" | ")), v.errorTitle, v.errorBody)
                       .arg(static_cast<int>(v.fix))
                       .arg(v.fixText, describeWidgetTexts(panel));
        } else {
            out += QString::fromLatin1("; no window");
        }
        out += QString::fromLatin1("; diag: ") + voice->diagnosticLines().join(QString::fromLatin1(" / "));
        return out;
    };

    if (cmd == QLatin1String("micbtn")) {
        QTextEdit*    edit   = visibleInput();
        MicButton*    mic    = edit ? MicButton::of(edit) : nullptr;
        const QString action = str("action", "info");
        const QPoint  offset(c.value(QString::fromLatin1("dx")).toInt(0), c.value(QString::fromLatin1("dy")).toInt(0)); // from the icon's centre
        say(QString::fromLatin1("micbtn: %1").arg(micState(edit)));
        say(QString::fromLatin1("micbtn: %1").arg(stripState()));
        say(QString::fromLatin1("micbtn: %1").arg(rowButtons(edit)));
        if (mic && action == QLatin1String("hover")) {
            const QPoint at = mic->iconRect().center();
            mic->setAttribute(Qt::WA_UnderMouse, true);
            QEvent enter(QEvent::Enter);
            QApplication::sendEvent(mic, &enter);
            sendMouse(mic, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
            mic->update();
        } else if (mic && action == QLatin1String("leave")) {
            mic->setAttribute(Qt::WA_UnderMouse, false);
            QEvent leave(QEvent::Leave);
            QApplication::sendEvent(mic, &leave);
            mic->update();
        } else if (mic && action == QLatin1String("tip")) {
            const QPoint at = mic->iconRect().center();
            QHelpEvent   tip(QEvent::ToolTip, at, mic->mapToGlobal(at));
            QApplication::sendEvent(mic, &tip);
            say(QString::fromLatin1("micbtn: tool tip shown %1 \"%2\"").arg(QToolTip::isVisible() ? 1 : 0).arg(QToolTip::text()));
        } else if (mic && (action == QLatin1String("click") || action == QLatin1String("press"))) {
            // A press records at once (a click is a tap: it records, then discards): never the real
            // microphone, generated sound for whatever this starts.
            VoiceController* voice  = m_chat->voice();
            const bool       starts = voice && (voice->phase() == VoiceController::Phase::Idle || voice->phase() == VoiceController::Phase::TooShort) && mic->isEnabled();
            const QString    fake   = ts3::dataDir() + QString::fromLatin1("/voice_fake.txt");
            if (starts) {
                QFile file(fake);
                if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    say(QString::fromLatin1("micbtn: can't write voice_fake.txt; not pressing"));
                    return true;
                }
                file.write(str("fake", "600000").toUtf8());
                file.close();
                say(QString::fromLatin1("micbtn: voice_fake.txt = ") + str("fake", "600000"));
            }
            const QPoint at = mic->iconRect().center() + offset;
            if (action == QLatin1String("press")) {
                // The recorder checks the physical button while held (it is up: these events are ours): it
                // reads this hold instead until release or up.
                m_micHeld = true;
                if (voice) {
                    const QPointer<SelfTest> self(this);
                    voice->setPointerHeldForTests([self] { return self && self->m_micHeld; });
                }
                sendMouse(mic, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
                sendMouse(mic, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
                say(QString::fromLatin1("micbtn: pressed at %1,%2 (enabled %3): button hold %4, recorder holding %5, phase %6")
                        .arg(at.x())
                        .arg(at.y())
                        .arg(mic->isEnabled() ? 1 : 0)
                        .arg(mic->holding() ? 1 : 0)
                        .arg(voice && voice->holding() ? 1 : 0)
                        .arg(phaseName()));
            } else {
                sendMouse(mic, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
                sendMouse(mic, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
                sendMouse(mic, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
                say(QString::fromLatin1("micbtn: clicked at %1,%2 (enabled %3)").arg(at.x()).arg(at.y()).arg(mic->isEnabled() ? 1 : 0));
            }
            later(1500, [fake, phaseName] {
                if (QFile::exists(fake) && phaseName() == QLatin1String("Idle")) {
                    QFile::remove(fake); // nothing started: no fake left for later
                    say(QString::fromLatin1("micbtn: nothing started, voice_fake.txt removed"));
                }
            });
        } else if (mic && action == QLatin1String("move")) {
            const QPoint at = mic->iconRect().center() + offset;
            sendMouse(mic, QEvent::MouseMove, at, Qt::NoButton, m_micHeld ? Qt::LeftButton : Qt::NoButton);
            say(QString::fromLatin1("micbtn: moved to %1,%2 (%3 px from the icon's centre): hold %4 cancelZone %5")
                    .arg(at.x())
                    .arg(at.y())
                    .arg(qRound(std::hypot(static_cast<double>(offset.x()), static_cast<double>(offset.y()))))
                    .arg(mic->holding() ? 1 : 0)
                    .arg(mic->inCancelZone() ? 1 : 0));
        } else if (action == QLatin1String("release") || action == QLatin1String("up")) {
            VoiceController* voice   = m_chat->voice();
            const bool       wasHeld = mic && mic->holding();
            m_micHeld                = false;
            if (action == QLatin1String("release")) {
                if (mic) {
                    const QPoint at = mic->iconRect().center() + offset;
                    sendMouse(mic, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
                    say(QString::fromLatin1("micbtn: released at %1,%2 (button hold was %3): phase %4").arg(at.x()).arg(at.y()).arg(wasHeld ? 1 : 0).arg(phaseName()));
                }
                if (voice)
                    voice->setPointerHeldForTests(&VoiceController::primaryButtonHeld); // the real mouse again
            } else {
                // Up without a release (let go where TeamSpeak didn't see it): the recorder finds it after
                // about 120 ms and keeps the recording in the window. The real mouse again after that.
                say(QString::fromLatin1("micbtn: up without a release (button hold %1)").arg(wasHeld ? 1 : 0));
                later(1000, [this] {
                    if (!m_micHeld && m_chat && m_chat->voice())
                        m_chat->voice()->setPointerHeldForTests(&VoiceController::primaryButtonHeld);
                });
            }
        }
        const QPointer<QTextEdit> guard(edit);
        later(c.value(QString::fromLatin1("afterMs")).toInt(600), [this, guard, micState, stripState] {
            if (m_chat) {
                say(QString::fromLatin1("micbtn: after: %1").arg(micState(guard.data())));
                say(QString::fromLatin1("micbtn: after: %1").arg(stripState()));
            }
        });
        grabLater(mic ? mic->parentWidget()->parentWidget() : nullptr, c.value(QString::fromLatin1("ms")).toInt(900));
        return false;
    }
    if (cmd == QLatin1String("voicestate")) {
        say(QString::fromLatin1("voicestate: %1").arg(voiceState()));
        say(QString::fromLatin1("voicestate: %1").arg(flags(ts3::currentConnection())));
        return true;
    }
    if (cmd == QLatin1String("disconnect")) {
        const uint64 sch = ts3::currentConnection();
        char*        nickRaw = nullptr;
        QByteArray   nick    = "TesterA";
        if (ts3::funcs.getClientSelfVariableAsString && ts3::funcs.getClientSelfVariableAsString(sch, CLIENT_NICKNAME, &nickRaw) == ERROR_ok)
            nick = ts3::takeString(nickRaw).toUtf8();
        say(QString::fromLatin1("disconnect: before: %1; %2").arg(flags(sch), micState(visibleInput())));
        const unsigned err = ts3::funcs.stopConnection(sch, "");
        say(QString::fromLatin1("disconnect: stopConnection(%1) error %2").arg(sch).arg(err));
        QList<int> probes;
        for (const QJsonValue& v : c.value(QString::fromLatin1("probeMs")).toArray())
            probes << v.toInt();
        for (const int ms : probes) {
            later(ms, [ms, sch, flags, micState, visibleInput, voiceState] {
                say(QString::fromLatin1("disconnect: +%1 ms: %2; %3").arg(ms).arg(flags(sch), micState(visibleInput())));
                say(QString::fromLatin1("disconnect: +%1 ms: %2").arg(ms).arg(voiceState()));
            });
        }
        // clickMicMs: a click on the mic button meanwhile (only while recording: it stops and sends, or keeps it)
        const int clickMicMs = c.value(QString::fromLatin1("clickMicMs")).toInt(-1);
        if (clickMicMs >= 0) {
            later(clickMicMs, [this, clickMicMs, visibleInput, micState] {
                VoiceController* voice = m_chat ? m_chat->voice() : nullptr;
                QTextEdit*       edit  = visibleInput();
                MicButton*       mic   = edit ? MicButton::of(edit) : nullptr;
                if (!voice || !mic || voice->phase() != VoiceController::Phase::Recording) {
                    say(QString::fromLatin1("disconnect: +%1 ms: no click (not recording): %2").arg(clickMicMs).arg(micState(edit)));
                    return;
                }
                const QPoint at   = mic->iconRect().center();
                const bool   held = mic->holding(); // a hold: this click's release is the hold's release
                sendMouse(mic, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
                sendMouse(mic, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
                if (held) {
                    m_micHeld = false;
                    voice->setPointerHeldForTests(&VoiceController::primaryButtonHeld);
                }
                say(QString::fromLatin1("disconnect: +%1 ms: mic clicked (hold %2): %3").arg(clickMicMs).arg(held ? 1 : 0).arg(micState(edit)));
            });
        }
        const int reconnectMs = c.value(QString::fromLatin1("reconnectMs")).toInt(6000);
        if (reconnectMs > 0) {
            later(reconnectMs, [sch, nick, flags] {
                uint64         tab = 0;
                const unsigned e   = ts3::funcs.guiConnect(PLUGIN_CONNECT_TAB_CURRENT, nick.constData(), "127.0.0.1:9987", "", nick.constData(), "", "", "", "", "", "", "", "", "", &tab);
                say(QString::fromLatin1("disconnect: reconnect in the current tab: error %1 tab %2 (was %3); %4").arg(e).arg(tab).arg(sch).arg(flags(sch)));
            });
        }
        next(c.value(QString::fromLatin1("ms")).toInt(800));
        return false;
    }
    *handled = false;
    return true;
}

// ============================================================================================
// 2.3 live pass A (chat and protocol): avatars on the localhost test server and the reaction rows of text
// messages, driven with the mouse. See the command list at the top.
// ============================================================================================

bool SelfTest::runPart6(const QString& cmd, const QJsonObject& c, bool* handled)
{
    *handled          = true;
    const auto    str = [&c](const char* key, const char* fallback) { return c.value(QString::fromLatin1(key)).toString(QString::fromLatin1(fallback)); };
    const uint64  sch = ts3::currentConnection();
    QTextBrowser* b   = m_chat->visibleChatBrowser();

    if (cmd == QLatin1String("hint.click")) { // 2.3.4: a left click on the newest newer-version hint link of the visible chat
        int     at = -1;
        QString href;
        for (QTextBlock block = b ? b->document()->lastBlock() : QTextBlock(); block.isValid() && at < 0; block = block.previous()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (f.isValid() && f.charFormat().anchorHref().contains(QLatin1String("#tsmupd-"))) {
                    at   = f.position() + f.length() / 2;
                    href = f.charFormat().anchorHref();
                    break;
                }
            }
        }
        if (at < 0) {
            say(QString::fromLatin1("hint.click: no hint link in the visible chat"));
            return true;
        }
        ensureShown(b, b->document()->findBlock(at));
        const QPoint pos = charRect(b, at).center();
        QWidget*     vp  = b->viewport();
        sendMouse(vp, QEvent::MouseMove, pos, Qt::NoButton, Qt::NoButton);
        sendMouse(vp, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
        sendMouse(vp, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
        say(QString::fromLatin1("hint.click: %1 clicked at %2,%3").arg(href.section(QLatin1Char('#'), 1)).arg(pos.x()).arg(pos.y()));
        return true;
    }
    if (cmd == QLatin1String("avatar")) {
        const QString action = str("action", "info");
        if (action == QLatin1String("set")) {
            QFile in(str("file", ""));
            if (!in.open(QIODevice::ReadOnly) || in.size() <= 0 || in.size() > 512 * 1024) {
                say(QString::fromLatin1("avatar: can't read ") + in.fileName());
                return true;
            }
            const QByteArray data = in.readAll();
            const QString    dir  = ts3::dataDir() + QString::fromLatin1("/debug/avatar_up");
            QDir().mkpath(dir);
            QFile out(dir + QString::fromLatin1("/avatar"));
            if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(data) != data.size()) {
                say(QString::fromLatin1("avatar: can't write ") + out.fileName());
                return true;
            }
            out.close();
            const QByteArray md5  = QCryptographicHash::hash(data, QCryptographicHash::Md5).toHex();
            const QByteArray from = QDir::toNativeSeparators(dir).toUtf8();
            anyID            ftid = 0;
            const unsigned   e    = ts3::funcs.sendFile(sch, 0, "", "/avatar", 1, 0, from.constData(), &ftid, "");
            say(QString::fromLatin1("avatar: upload of %1 bytes: error %2 transfer %3 md5 %4").arg(data.size()).arg(e).arg(ftid).arg(QString::fromLatin1(md5)));
            if (e != ERROR_ok)
                return true;
            later(2500, [this, sch, ftid, md5, dir] {
                int            status = -1;
                const unsigned se     = ts3::funcs.getTransferStatus ? ts3::funcs.getTransferStatus(ftid, &status) : 1u;
                const unsigned e1     = ts3::funcs.setClientSelfVariableAsString(sch, CLIENT_FLAG_AVATAR, md5.constData());
                const unsigned e2     = ts3::funcs.flushClientSelfUpdates(sch, nullptr);
                QFile::remove(dir + QString::fromLatin1("/avatar"));
                QDir().rmdir(dir);
                say(QString::fromLatin1("avatar: transfer %1 status %2 (error %3); CLIENT_FLAG_AVATAR set (error %4 / %5)").arg(ftid).arg(status).arg(se).arg(e1).arg(e2));
                next(1500);
            });
            return false;
        }
        if (action == QLatin1String("clear")) {
            const QString    name  = QLatin1Char('/') + chatavatars::cacheFileName(ts3::ownUid(sch));
            const QByteArray utf8  = name.toUtf8();
            const char*      files[] = {utf8.constData(), nullptr};
            const unsigned   e0    = name.size() > 8 ? ts3::funcs.requestDeleteFile(sch, 0, "", files, "") : 1u;
            const unsigned   e1    = ts3::funcs.setClientSelfVariableAsString(sch, CLIENT_FLAG_AVATAR, "");
            const unsigned   e2    = ts3::funcs.flushClientSelfUpdates(sch, nullptr);
            say(QString::fromLatin1("avatar: cleared: delete %1 (error %2), CLIENT_FLAG_AVATAR empty (error %3 / %4)").arg(name.left(16) + QString::fromLatin1("...")).arg(e0).arg(e1).arg(e2));
            next(1500);
            return false;
        }
        // info: every client of our channel, then the layout's pictures
        anyID* clients = nullptr;
        if (ts3::funcs.getChannelClientList(sch, ts3::ownChannel(sch), &clients) == ERROR_ok && clients) {
            for (int i = 0; clients[i]; ++i) {
                char           path[1024] = {};
                const unsigned e          = ts3::funcs.getAvatar(sch, clients[i], path, sizeof(path));
                path[sizeof(path) - 1]    = '\0';
                char*   raw               = nullptr;
                QString flag, nick;
                if (ts3::funcs.getClientVariableAsString(sch, clients[i], CLIENT_FLAG_AVATAR, &raw) == ERROR_ok)
                    flag = ts3::takeString(raw);
                if (ts3::funcs.getClientVariableAsString(sch, clients[i], CLIENT_NICKNAME, &raw) == ERROR_ok)
                    nick = ts3::takeString(raw);
                const QFileInfo file(QString::fromUtf8(path));
                say(QString::fromLatin1("avatar: client %1 \"%2\"%3 flag \"%4\" getAvatar error %5 file %6 (%7 bytes)")
                        .arg(clients[i])
                        .arg(nick, clients[i] == ts3::ownClientId(sch) ? QString::fromLatin1(" (own)") : QString(), flag)
                        .arg(e)
                        .arg(e == ERROR_ok ? file.fileName() : QString::fromLatin1("-"))
                        .arg(e == ERROR_ok && file.isFile() ? file.size() : -1));
            }
            ts3::funcs.freeMemory(clients);
        }
        if (ChatLayout* lay = m_chat->layout()) {
            for (auto it = lay->m_avatars.cbegin(); it != lay->m_avatars.cend(); ++it) {
                const QString uid = it.key().section(QLatin1Char('|'), 1);
                say(QString::fromLatin1("avatar: layout uid %1... picture %2 loading %3 file %4")
                        .arg(uid.left(6))
                        .arg(it->image.isNull() ? QString::fromLatin1("none (initials)") : QString::fromLatin1("%1x%2").arg(it->image.width()).arg(it->image.height()))
                        .arg(it->loading ? 1 : 0)
                        .arg(QFileInfo(it->file).fileName()));
            }
            if (b)
                say(QString::fromLatin1("avatar: ") + lay->describe(b));
        }
        return true;
    }

    if (cmd == QLatin1String("winsize")) { // the second test client's window only (its own config dir): room for the chat
        QWidget* mw = m_chat->mainWindow();
        if (!mw) {
            say(QString::fromLatin1("winsize: no main window"));
            return true;
        }
        mw->resize(c.value(QString::fromLatin1("w")).toInt(mw->width()), c.value(QString::fromLatin1("h")).toInt(mw->height()));
        const int chat = c.value(QString::fromLatin1("chat")).toInt(0);
        QString   splitter;
        if (chat > 0 && b) {
            for (QWidget* w = b; w && w != mw; w = w->parentWidget()) {
                auto* split = qobject_cast<QSplitter*>(w->parentWidget());
                if (!split || split->orientation() != Qt::Vertical)
                    continue;
                const int index = split->indexOf(w);
                QList<int> sizes = split->sizes();
                int        total = 0;
                for (int v : sizes)
                    total += v;
                if (index < 0 || sizes.size() < 2 || total <= chat)
                    continue;
                for (int i = 0; i < sizes.size(); ++i)
                    sizes[i] = i == index ? chat : (total - chat) / (sizes.size() - 1);
                split->setSizes(sizes);
                splitter = QString::fromLatin1(" (splitter %1 of %2 set)").arg(index).arg(sizes.size());
                break;
            }
        }
        say(QString::fromLatin1("winsize: %1x%2, chat %3x%4%5").arg(mw->width()).arg(mw->height()).arg(b ? b->width() : 0).arg(b ? b->height() : 0).arg(splitter));
        next(800);
        return false;
    }
    if (cmd == QLatin1String("ownplaces")) { // 2.3.1: the visible chat's bubbles as laid out (viewport x), the scroll bars, its end
        ChatLayout* lay = m_chat->layout();
        const auto  it  = lay && b ? lay->m_views.constFind(b) : decltype(lay->m_views.constFind(b))();
        if (!lay || !b || it == lay->m_views.constEnd()) {
            say(QString::fromLatin1("ownplaces: no visible chat"));
            return true;
        }
        const layoutdoc::Env& env  = it->env;
        QTextDocument*        doc  = b->document();
        QWidget*              vp   = b->viewport();
        QScrollBar*           vb   = b->verticalScrollBar();
        QScrollBar*           hb   = b->horizontalScrollBar();
        const int             last = c.value(QString::fromLatin1("last")).toInt(12);
        const int             from = qMax(0, doc->blockCount() - last);
        const qreal           sx   = hb->value();
        const qreal           sy   = vb->value();
        say(QString::fromLatin1("ownplaces: viewport %1x%2, vbar %3 %4/%5, hbar %6 max %7, textWidth %8, contentWidth %9, own right %10, edge %11, margins ltr %12 rtl %13 (kept %14), end gap %15")
                .arg(vp->width())
                .arg(vp->height())
                .arg(vb->isVisible() ? QString::fromLatin1("shown") : QString::fromLatin1("hidden"))
                .arg(vb->value())
                .arg(vb->maximum())
                .arg(hb->isVisible() ? QString::fromLatin1("shown") : QString::fromLatin1("hidden"))
                .arg(hb->maximum())
                .arg(doc->textWidth())
                .arg(env.contentWidth)
                .arg(env.ownRight ? 1 : 0)
                .arg(layoutdoc::ownRightEdge(env))
                .arg(layoutdoc::ownRightMargin(doc, env, false))
                .arg(layoutdoc::ownRightMargin(doc, env, true))
                .arg(it->ownMargin)
                .arg(layoutdoc::endGapExtra(doc)));
        QMap<int, int> rightEdges; // bubble right edge (viewport x) -> how many
        int            own = 0, others = 0, overflow = 0;
        qreal          othersLeft = 1e9, maxRight = -1e9;
        ChatTextReactions* tr = m_chat->m_textReactions;
        for (QTextBlock tb = doc->findBlockByNumber(from); tb.isValid(); tb = tb.next()) {
            if (!tb.isVisible())
                continue;
            const layoutbubbles::Item item = layoutbubbles::itemOf(tb, env);
            if (item.kind == layoutbubbles::Kind::None)
                continue;
            const QRectF bubble = item.rect.translated(-sx, -sy);
            maxRight            = qMax(maxRight, bubble.right());
            // the block's widest line on the bubble (a reply row above it is not), past its right edge: overflow
            qreal              lineRight = -1e9;
            const QTextLayout* tl        = tb.layout();
            const QRectF       br        = doc->documentLayout()->blockBoundingRect(tb);
            for (int i = 0; tl && i < tl->lineCount(); ++i) {
                const QRectF r = tl->lineAt(i).naturalTextRect().translated(br.topLeft() - QPointF(sx, sy));
                if (r.bottom() > bubble.top() + 0.5)
                    lineRight = qMax(lineRight, r.right());
            }
            const bool over = lineRight > bubble.right() + 0.5;
            overflow += over ? 1 : 0;
            const QString text = visible(replydoc::parseBlock(tb).text.left(28));
            if (item.kind == layoutbubbles::Kind::Pill) {
                continue;
            }
            if (!item.right) {
                ++others;
                othersLeft = qMin(othersLeft, bubble.left());
                say(QString::fromLatin1("ownplaces: block %1 LEFT own %2 bubble x %3..%4 y %5..%6 widest line %7%8 \"%9\"")
                        .arg(tb.blockNumber())
                        .arg(item.own ? 1 : 0)
                        .arg(bubble.left(), 0, 'f', 1)
                        .arg(bubble.right(), 0, 'f', 1)
                        .arg(bubble.top(), 0, 'f', 1)
                        .arg(bubble.bottom(), 0, 'f', 1)
                        .arg(lineRight, 0, 'f', 1)
                        .arg(over ? QString::fromLatin1(" OVERFLOW") : QString(), text));
                continue;
            }
            ++own;
            rightEdges[qRound(bubble.right())] += 1;
            const layoutdoc::OwnPlace p   = layoutdoc::ownPlace(tb, env);
            const QTextBlockFormat    bf  = tb.blockFormat();
            QString                   row = QString::fromLatin1("none");
            const textreactdoc::Row   rr  = textreactdoc::rowOf(tb);
            if (tr && rr.exists()) {
                ChatTextReactions::View* tv  = tr->viewFor(b);
                const QRectF             obj = tr->objectRect(b, tb.blockNumber());
                if (tv && obj.isValid()) {
                    const rx::RowLayout rl = tr->layoutFor(*tv, rr.key, tr->lookOf(b), true, layoutformat::isOwnRightAligned(tb));
                    QStringList         pills;
                    for (const QRectF& pill : rl.pills)
                        pills << QString::fromLatin1("%1..%2").arg(obj.left() + pill.left(), 0, 'f', 1).arg(obj.left() + pill.right(), 0, 'f', 1);
                    row = QString::fromLatin1("object x %1..%2, pills [%3], add pill %4..%5")
                              .arg(obj.left(), 0, 'f', 1)
                              .arg(obj.right(), 0, 'f', 1)
                              .arg(pills.join(QString::fromLatin1(" ")))
                              .arg(obj.left() + rl.addPill.left(), 0, 'f', 1)
                              .arg(obj.left() + rl.addPill.right(), 0, 'f', 1);
                }
            }
            say(QString::fromLatin1("ownplaces: block %1 RIGHT rtl %2 fitted %3 lines %4 (from %5) content x %6..%7 bubble x %8..%9 y %10..%11 time %12 \"%13\" x %14..%15 widest line %16%17; row %18 \"%19\"")
                    .arg(tb.blockNumber())
                    .arg(layoutformat::isOwnRightAligned(tb) ? 1 : 0)
                    .arg(bf.doubleProperty(layoutformat::kOwnFit), 0, 'f', 1)
                    .arg(p.lines)
                    .arg(p.first)
                    .arg(p.left - sx, 0, 'f', 1)
                    .arg(p.right - sx, 0, 'f', 1)
                    .arg(bubble.left(), 0, 'f', 1)
                    .arg(bubble.right(), 0, 'f', 1)
                    .arg(bubble.top(), 0, 'f', 1)
                    .arg(bubble.bottom(), 0, 'f', 1)
                    .arg(p.time)
                    .arg(p.timeText)
                    .arg(p.timeRect.left() - sx, 0, 'f', 1)
                    .arg(p.timeRect.right() - sx, 0, 'f', 1)
                    .arg(lineRight, 0, 'f', 1)
                    .arg(over ? QString::fromLatin1(" OVERFLOW") : QString())
                    .arg(row, text));
        }
        // the chat's end: the newest visible block's bubble (or row) bottom against the viewport's bottom
        QTextBlock lastShown = doc->lastBlock();
        while (lastShown.isValid() && !lastShown.isVisible())
            lastShown = lastShown.previous();
        qreal bottom = -1;
        if (lastShown.isValid()) {
            const layoutbubbles::Item item = layoutbubbles::itemOf(lastShown, env);
            bottom = item.kind != layoutbubbles::Kind::None ? item.rect.bottom() : doc->documentLayout()->blockBoundingRect(lastShown).bottom();
        }
        QStringList edges;
        for (auto e = rightEdges.cbegin(); e != rightEdges.cend(); ++e)
            edges << QString::fromLatin1("%1 x%2").arg(e.key()).arg(e.value());
        say(QString::fromLatin1("ownplaces: %1 right, %2 left (leftmost %3), right edges [%4], rightmost bubble %5 of viewport %6, overflow %7; last block %8 bottom %9 -> room under it %10 px (scroll %11/%12, document height %13)")
                .arg(own)
                .arg(others)
                .arg(others ? othersLeft : -1, 0, 'f', 1)
                .arg(edges.join(QString::fromLatin1(", ")))
                .arg(maxRight, 0, 'f', 1)
                .arg(vp->width())
                .arg(overflow)
                .arg(lastShown.blockNumber())
                .arg(bottom, 0, 'f', 1)
                .arg(bottom >= 0 ? vp->height() - (bottom - sy) : -1, 0, 'f', 1)
                .arg(vb->value())
                .arg(vb->maximum())
                .arg(doc->documentLayout()->documentSize().height(), 0, 'f', 1));
        return true;
    }
    if (cmd == QLatin1String("textrow")) {
        ChatTextReactions* tr = m_chat->m_textReactions;
        if (!b || !tr || !tr->m_hub) {
            say(QString::fromLatin1("textrow: no chat or no text reactions"));
            return true;
        }
        int nth   = c.value(QString::fromLatin1("nth")).toInt(0);
        int block = -1;
        for (QTextBlock x = b->document()->lastBlock(); x.isValid() && block < 0; x = x.previous()) {
            if (textreactdoc::identify(x).text.contains(str("text", "")) && nth-- <= 0)
                block = x.blockNumber();
        }
        if (block < 0) {
            say(QString::fromLatin1("textrow: no message with \"%1\"").arg(str("text", "")));
            return true;
        }
        const QTextBlock tb = b->document()->findBlockByNumber(block);
        ensureShown(b, tb);
        QWidget*     vp     = b->viewport();
        const QPoint onText = charRect(b, tb.position() + qMin(2, qMax(0, tb.length() - 2))).center();
        sendMouse(vp, QEvent::MouseMove, onText, Qt::NoButton, Qt::NoButton); // the message hovered: its add pill shows
        const QPointer<QTextBrowser> guard(b);
        later(400, [this, guard, block, c] {
            ChatTextReactions* tr = m_chat ? m_chat->m_textReactions : nullptr;
            if (!guard || !tr) {
                next(0);
                return;
            }
            QTextBrowser*            b      = guard.data();
            QWidget*                 vp     = b->viewport();
            const bool               add    = c.value(QString::fromLatin1("add")).toBool();
            const int                which  = reactionOf(c);
            const textreactdoc::Row  row    = textreactdoc::rowOf(b->document()->findBlockByNumber(block));
            QRect                    zone;
            if (add) {
                ChatTextReactions::View* v   = tr->viewFor(b);
                const QRectF             obj = tr->objectRect(b, block);
                if (v && obj.isValid() && row.exists())
                    zone = tr->layoutFor(*v, row.key, tr->lookOf(b), true, layoutformat::isOwnRightAligned(b->document()->findBlockByNumber(block))) // 2.3.1: mirrored
                               .addPill.translated(obj.topLeft())
                               .toAlignedRect();
            } else {
                zone = tr->pillRect(b, block, which);
            }
            if (zone.isEmpty()) {
                say(QString::fromLatin1("textrow: block %1 has %2 (row %3)").arg(block).arg(add ? QString::fromLatin1("no add pill") : QString::fromLatin1("no pill %1").arg(reactionName(which))).arg(row.exists() ? 1 : 0));
                next(0);
                return;
            }
            const QPoint at = zone.center();
            sendMouse(vp, QEvent::MouseMove, at, Qt::NoButton, Qt::NoButton);
            say(QString::fromLatin1("textrow: block %1 %2 at %3,%4 (%5x%6); cursor %7; rows in chat %8")
                    .arg(block)
                    .arg(add ? QString::fromLatin1("add pill") : QString::fromLatin1("pill %1").arg(reactionName(which)))
                    .arg(at.x())
                    .arg(at.y())
                    .arg(zone.width())
                    .arg(zone.height())
                    .arg(static_cast<int>(vp->cursor().shape()))
                    .arg(tr->rowCount(b)));
            if (c.value(QString::fromLatin1("tip")).toBool()) {
                QHelpEvent tip(QEvent::ToolTip, at, vp->mapToGlobal(at));
                QApplication::sendEvent(vp, &tip);
                say(QString::fromLatin1("textrow: tool tip \"%1\"").arg(QToolTip::text()));
            }
            if (c.value(QString::fromLatin1("click")).toBool()) {
                sendMouse(vp, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
                sendMouse(vp, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
                QWidget* popup = QApplication::activePopupWidget();
                QString  where;
                if (popup) { // 2.3.1 live test: where it opened (viewport coordinates), against the pill clicked
                    const QPoint tl = vp->mapFromGlobal(popup->mapToGlobal(QPoint(0, 0)));
                    where           = QString::fromLatin1(" at %1,%2 %3x%4 (viewport)").arg(tl.x()).arg(tl.y()).arg(popup->width()).arg(popup->height());
                }
                say(QString::fromLatin1("textrow: clicked; popup %1%2").arg(popup ? popup->objectName() : QString::fromLatin1("none"), where));
            }
            const QString grab = c.value(QString::fromLatin1("grab")).toString();
            if (!grab.isEmpty())
                say(QString::fromLatin1("textrow: -> ") + saveGrab(vp, grab));
            next(700);
        });
        return false;
    }
    *handled = false;
    return true;
}

// ============================================================================================
// 2.4 live pass A (link previews):
//   {"cmd":"settings.check","text":"Show previews for links","value":false}
//                                   a check box of the open Settings window by its text ('&' ignored): its state,
//                                   and a click on it when value differs (a greyed-out box is left alone)
//   {"cmd":"settings.apply"}  {"cmd":"settings.close"}   the window's Apply button / Cancel
//   {"cmd":"lp.log"}                the link-preview hub's counters, its store and the sender's jobs
//   {"cmd":"lp.forge","find":"text","template":"text","title":"...","author":"...","pm":"nick"}
//                                   an LP made by hand and sent as ours: for the link of the newest message of the
//                                   visible chat containing find (anyone's: a forged one when it is someone else's),
//                                   with the files of the announcement our store holds for the message containing
//                                   template (or "templateKind":"y|i|g|v": the newest stored one of that kind);
//                                   title / author replace the template's (YouTube); pm: to that client as a private
//                                   chat's LP instead of the channel
// ============================================================================================

bool SelfTest::runPart7(const QString& cmd, const QJsonObject& c, bool* handled)
{
    *handled          = true;
    const auto    str = [&c](const char* key, const char* fallback) { return c.value(QString::fromLatin1(key)).toString(QString::fromLatin1(fallback)); };
    const uint64  sch = ts3::currentConnection();
    QTextBrowser* b   = m_chat->visibleChatBrowser();

    if (cmd == QLatin1String("settings.check") || cmd == QLatin1String("settings.apply") || cmd == QLatin1String("settings.close")
        || cmd == QLatin1String("settings.combo") || cmd == QLatin1String("settings.button") || cmd == QLatin1String("settings.spin")
        || cmd == QLatin1String("settings.click")) {
        QWidget* dialog = m_hooks.settingsDialog ? m_hooks.settingsDialog() : nullptr;
        if (!dialog) {
            say(cmd + QString::fromLatin1(": no settings dialog"));
            return true;
        }
        // 2.5 regression live pass: a spin box by its accessible name or its form label ('&' ignored), e.g.
        // {"cmd":"settings.spin","text":"Download videos","value":15} sets it as typing does (the dialog's own signals run);
        // without "value" it only reports.
        if (cmd == QLatin1String("settings.spin")) {
            const QString want = str("text", "");
            QSpinBox*     spin = nullptr;
            for (QSpinBox* box : settingsControls<QSpinBox>(dialog)) {
                if (!want.isEmpty() && box->accessibleName().contains(want, Qt::CaseInsensitive)) {
                    spin = box;
                    break;
                }
            }
            for (QLabel* label : settingsControls<QLabel>(dialog)) {
                if (spin || want.isEmpty())
                    break;
                if (auto* buddy = qobject_cast<QSpinBox*>(label->buddy()); buddy && withoutMnemonic(label->text()).contains(want, Qt::CaseInsensitive))
                    spin = buddy;
            }
            if (!spin) {
                say(QString::fromLatin1("settings.spin: no spin box \"%1\"").arg(want));
                return true;
            }
            QString out = QString::fromLatin1("settings.spin: \"%1\" %2 (\"%3\") enabled %4").arg(want).arg(spin->value()).arg(spin->text()).arg(spin->isEnabled() ? 1 : 0);
            if (c.contains(QString::fromLatin1("value"))) {
                spin->setValue(c.value(QString::fromLatin1("value")).toInt()); // valueChanged, as typed
                out += QString::fromLatin1(" -> %1 (\"%2\")").arg(spin->value()).arg(spin->text());
            }
            say(out);
            return true;
        }
        // 2.5 zoom live pass: a combo box by its accessible name, e.g. {"cmd":"settings.combo","text":"Preview size",
        // "value":"Large"} picks that item as the user does (the dialog's own signals run); without "value" it only reports.
        if (cmd == QLatin1String("settings.combo")) {
            const QString want  = str("text", "");
            QComboBox*    combo = nullptr;
            for (QComboBox* box : settingsControls<QComboBox>(dialog)) {
                if (!want.isEmpty() && box->accessibleName().contains(want, Qt::CaseInsensitive)) {
                    combo = box;
                    break;
                }
            }
            if (!combo) {
                say(QString::fromLatin1("settings.combo: no combo box \"%1\"").arg(want));
                return true;
            }
            QString out = QString::fromLatin1("settings.combo: \"%1\" \"%2\" (data %3) enabled %4 tip \"%5\"")
                              .arg(combo->accessibleName(), combo->currentText(), combo->currentData().toString())
                              .arg(combo->isEnabled() ? 1 : 0)
                              .arg(combo->toolTip());
            if (c.contains(QString::fromLatin1("value"))) {
                const int index = combo->findText(str("value", ""), Qt::MatchFixedString);
                if (index < 0) {
                    out += QString::fromLatin1(" -> no item ") + str("value", "");
                } else {
                    combo->setCurrentIndex(index); // currentIndexChanged, as a pick from the list
                    out += QString::fromLatin1(" -> \"%1\" (data %2)").arg(combo->currentText(), combo->currentData().toString());
                }
            }
            // 2.7 live (L-F6-4): the Chat page's preview of TS Media's lines, as it paints them now.
            if (const auto* preview = settingsControls<LinePreview>(dialog).value(0))
                out += QString::fromLatin1("; preview base %1 accent %2 warning %3").arg(preview->base().name(), preview->accent().name(), preview->warning().name());
            say(out);
            return true;
        }
        // {"cmd":"settings.button","name":"ok"|"restore"|"cancel"}: that button clicked (Apply: settings.apply). 2.7: the bar
        // has two button boxes (Restore defaults on its own).
        if (cmd == QLatin1String("settings.button")) {
            const QString name = str("name", "");
            const QDialogButtonBox::StandardButton which = name == QLatin1String("ok")        ? QDialogButtonBox::Ok
                                                           : name == QLatin1String("restore") ? QDialogButtonBox::RestoreDefaults
                                                                                              : QDialogButtonBox::Cancel;
            QPushButton* button = settingsButton(dialog, which);
            QPushButton* apply  = settingsButton(dialog, QDialogButtonBox::Apply);
            say(QString::fromLatin1("settings.button: %1 %2 (Apply enabled %3)")
                    .arg(name, button ? QString::fromLatin1("clicked") : QString::fromLatin1("not found"))
                    .arg(apply && apply->isEnabled() ? 1 : 0));
            if (button)
                button->click();
            next(1500);
            return false;
        }
        if (cmd == QLatin1String("settings.close")) {
            closeSettings(dialog); // the Cancel button: unsaved changes are dropped without the question (2.7 M2)
            say(QString::fromLatin1("settings.close: closed"));
            next(600);
            return false;
        }
        if (cmd == QLatin1String("settings.apply")) {
            QPushButton* apply = settingsButton(dialog, QDialogButtonBox::Apply);
            say(QString::fromLatin1("settings.apply: %1").arg(apply ? QString::fromLatin1("enabled %1").arg(apply->isEnabled() ? 1 : 0) : QString::fromLatin1("no Apply button")));
            if (apply && apply->isEnabled())
                apply->click();
            next(1500);
            return false;
        }
        // 2.7 F3: {"cmd":"settings.click","name":"Larger chat text"}: a button by accessible name or text (no access-key
        // marks), clicked as the user does (its page shown first). The chat text size's -, + and Reset act at once.
        if (cmd == QLatin1String("settings.click")) {
            const QString want   = str("name", "");
            QPushButton*  button = nullptr;
            for (QPushButton* candidate : settingsControls<QPushButton>(dialog)) {
                if (!want.isEmpty() && (candidate->accessibleName().compare(want, Qt::CaseInsensitive) == 0
                                        || withoutMnemonic(candidate->text()).compare(want, Qt::CaseInsensitive) == 0)) {
                    button = candidate;
                    break;
                }
            }
            if (!button) {
                say(QString::fromLatin1("settings.click: no button \"%1\"").arg(want));
                return true;
            }
            showSettingsPageOf(dialog, button);
            const bool enabled = button->isEnabled();
            if (enabled)
                button->click();
            say(QString::fromLatin1("settings.click: \"%1\" %2 (%3)")
                    .arg(want, enabled ? QString::fromLatin1("clicked") : QString::fromLatin1("greyed out, not clicked"), button->accessibleDescription()));
            return true;
        }
        // 2.7 (L12): the switch whose text (no access-key marks) is exactly text, else the one it starts (when only one
        // does), else the first that contains it (2.6 scripts: "Show spoilers without blurring" still finds "... blurring
        // or hiding"). Its page is shown first, so a grab shows it.
        const QString want  = str("text", "");
        QCheckBox*    found = nullptr;
        if (!want.isEmpty()) {
            QList<QCheckBox*> prefixed;
            QCheckBox*        contains = nullptr;
            for (QCheckBox* box : settingsControls<QCheckBox>(dialog)) {
                const QString text = withoutMnemonic(box->text());
                if (text.compare(want, Qt::CaseInsensitive) == 0) {
                    found = box;
                    break;
                }
                if (text.startsWith(want, Qt::CaseInsensitive))
                    prefixed << box;
                if (!contains && text.contains(want, Qt::CaseInsensitive))
                    contains = box;
            }
            if (!found)
                found = prefixed.size() == 1 ? prefixed.first() : prefixed.isEmpty() ? contains : nullptr;
        }
        if (!found) {
            say(QString::fromLatin1("settings.check: no check box \"%1\"").arg(want));
            return true;
        }
        showSettingsPageOf(dialog, found);
        const auto state = [found] {
            return QString::fromLatin1("checked %1 enabled %2").arg(found->isChecked() ? 1 : 0).arg(found->isEnabled() ? 1 : 0);
        };
        QString out = QString::fromLatin1("settings.check: \"%1\" %2").arg(withoutMnemonic(found->text()), state());
        if (c.contains(QString::fromLatin1("value")) && c.value(QString::fromLatin1("value")).toBool() != found->isChecked()) {
            if (found->isEnabled()) {
                found->click(); // as the user does: toggled, the dialog's own handlers run
                out += QString::fromLatin1(" -> clicked: ") + state();
            } else {
                out += QString::fromLatin1(" -> greyed out, not changed");
            }
        }
        say(out);
        return true;
    }
    if (cmd == QLatin1String("lp.log")) {
        linkpreview::Hub* hub = linkpreview::Hub::instance();
        const Settings&   s   = Settings::instance();
        if (!hub) {
            say(QString::fromLatin1("lp.log: no hub"));
            return true;
        }
        const linkpreview::Hub::Counters            n = hub->counters();
        const linkpreview::SenderPipeline::Counters p = hub->pipeline()->counters();
        say(QString::fromLatin1("lp.log: show %1 make %2 inline %3; LP received %4 accepted %5 rejected %6 rate-limited %7 unmatched %8, waiting %9, stored %10; "
                                "sender started %11 announced %12 failed %13 skipped %14 reused %15")
                .arg(s.showLinkPreviews ? 1 : 0)
                .arg(s.makeLinkPreviews ? 1 : 0)
                .arg(s.inlinePreviews ? 1 : 0)
                .arg(n.received)
                .arg(n.accepted)
                .arg(n.rejected)
                .arg(n.rateLimited)
                .arg(n.unmatched)
                .arg(hub->waitingCount())
                .arg(hub->store()->count())
                .arg(p.started)
                .arg(p.announced)
                .arg(p.failed)
                .arg(p.skipped)
                .arg(p.reused)
            // 2.4 auto-load (appended: scripts parse the fields above)
            + QString::fromLatin1("; auto %1; LPNO received %2 accepted %3 kept %4; sender skip notices %5; own links %6")
                  .arg(s.autoLoadLinkPreviews ? 1 : 0)
                  .arg(n.skipsReceived)
                  .arg(n.skipsAccepted)
                  .arg(hub->skipCount())
                  .arg(p.skipNotices)
                  .arg(hub->pipeline()->ownLinkCount())
            // live pass C: the plugin never registers a metatype (an unload would leave Qt pointing at freed code)
            + QString::fromLatin1("; metatypes Result %1 Announcement %2")
                  .arg(QMetaType::type("linkpreview::Result"))
                  .arg(QMetaType::type("linkpreview::Announcement"))
            // 2.5 (appended): LPX and LPXNO, the intake notices, the web cards switch, the LPX cap used last
            + QString::fromLatin1("; LPX received %1 accepted %2; LPXNO received %3 accepted %4; sender LPX %5 LPXNO %6 (nothing %7, cross-site %8) "
                                  "intake notices %9; web cards %10; LPX cap %11")
                  .arg(n.lpxReceived)
                  .arg(n.lpxAccepted)
                  .arg(n.lpxSkipsReceived)
                  .arg(n.lpxSkipsAccepted)
                  .arg(p.lpxSent)
                  .arg(p.lpxSkips)
                  .arg(p.lpxSkipsNothing)
                  .arg(p.lpxSkipsCrossSite)
                  .arg(p.intakeNotices)
                  .arg(s.showWebCards ? 1 : 0)
                  .arg(p.lpxCapUsed > 0 ? p.lpxCapUsed : linkpreview::kLpxShortCap));
        return true;
    }
    if (cmd == QLatin1String("lp.forge")) {
        linkpreview::Hub*  hub   = linkpreview::Hub::instance();
        PeerHub*           peers = PeerHub::instance();
        ChatTextReactions* text  = m_chat->m_textReactions;
        if (!b || !hub || !peers || !peers->link() || !text) {
            say(QString::fromLatin1("lp.forge: no chat, hub or transport"));
            return true;
        }
        // The newest message block of the visible chat whose text contains part.
        const auto blockWith = [b](const QString& part) {
            for (QTextBlock tb = b->document()->lastBlock(); tb.isValid(); tb = tb.previous()) {
                if (!part.isEmpty() && textreactdoc::identify(tb).text.contains(part))
                    return tb;
            }
            return QTextBlock();
        };
        const QTextBlock target   = blockWith(str("find", ""));
        const QTextBlock template_ = blockWith(str("template", ""));
        const QString    key      = target.isValid() ? text->keyOf(b, target.blockNumber()) : QString();
        const QString    tkey     = template_.isValid() ? text->keyOf(b, template_.blockNumber()) : QString();
        linkpreview::Target link;
        for (auto it = target.isValid() ? target.begin() : QTextBlock::iterator(); target.isValid() && !it.atEnd() && link.kind == linkpreview::Kind::None; ++it) {
            const QTextCharFormat f = it.fragment().charFormat();
            if (f.isAnchor() && f.anchorHref().startsWith(QLatin1String("http"), Qt::CaseInsensitive))
                link = linkpreview::classify(f.anchorHref());
        }
        QVector<linkpreview::Announcement> templates = tkey.isEmpty() ? QVector<linkpreview::Announcement>() : hub->store()->forMessage(tkey);
        if (templates.isEmpty() && c.contains(QString::fromLatin1("templateKind"))) {
            // A stored announcement of that kind (link-previews.json's "k": y i g v), the newest, whose message
            // may not be in this chat (TeamSpeak restarted, another chat).
            const QJsonArray entries = QJsonDocument::fromJson(hub->store()->toJson(QDateTime::currentSecsSinceEpoch())).object().value(QString::fromLatin1("entries")).toArray();
            for (int i = entries.size() - 1; i >= 0 && templates.isEmpty(); --i) {
                const QJsonObject e = entries.at(i).toObject();
                if (e.value(QString::fromLatin1("k")).toString() != str("templateKind", "i"))
                    continue;
                for (const linkpreview::Announcement& a : hub->store()->forMessage(e.value(QString::fromLatin1("m")).toString())) {
                    if (a.urlKey == e.value(QString::fromLatin1("u")).toString())
                        templates << a;
                }
            }
        }
        if (key.isEmpty() || link.kind == linkpreview::Kind::None || templates.isEmpty()) {
            say(QString::fromLatin1("lp.forge: message key \"%1\", link kind %2, %3 template(s): nothing sent").arg(key).arg(static_cast<int>(link.kind)).arg(templates.size()));
            return true;
        }
        linkpreview::Announcement a = templates.first();
        a.messageKey               = QString();
        a.urlKey                   = link.key;
        a.channelId                = ts3::ownChannel(sch);
        a.sch                      = sch;
        a.senderUid                = ts3::ownUid(sch);
        if (c.contains(QString::fromLatin1("title")))
            a.title = str("title", "");
        if (c.contains(QString::fromLatin1("author")))
            a.author = str("author", "");
        const QString     pm    = str("pm", "");
        const anyID       clid  = pm.isEmpty() ? 0 : ts3::clientIdByNickname(sch, pm);
        const proto::Scope scope = pm.isEmpty() ? proto::Scope::Channel : proto::Scope::Private;
        a.privateChat           = scope == proto::Scope::Private;
        const QByteArray      wire    = textreact::wireRefOf(key, QDateTime::currentSecsSinceEpoch());
        const proto::Message  message = linkpreview::makeMessage(a, scope, wire);
        if (message.type.isEmpty() || (!pm.isEmpty() && clid == 0)) {
            say(QString::fromLatin1("lp.forge: the LP breaks a rule (or no client \"%1\"): nothing sent").arg(pm));
            return true;
        }
        const peers::Target to = pm.isEmpty() ? peers::Target::toChannel() : peers::Target::toClients({clid});
        say(QString::fromLatin1("lp.forge: for block %1 key %2 (%3 %4, url key %5) with the files of %6 (kind %7 \"%8\"), wire %9, %10")
                .arg(target.blockNumber())
                .arg(key, QString::fromLatin1(linkpreview::kindName(link.kind)), link.host, link.key, tkey)
                .arg(static_cast<int>(a.kind))
                .arg(a.title.left(80), QString::fromLatin1(wire), pm.isEmpty() ? QString::fromLatin1("to the channel") : QString::fromLatin1("to %1 (clid %2)").arg(pm).arg(clid)));
        peers->link()->sendWith(sch, message, to, PluginLink::Priority::Background, [](peers::SendResult result) {
            say(QString::fromLatin1("lp.forge: sent, result %1").arg(static_cast<int>(result)));
        });
        next(1500);
        return false;
    }
    *handled = false;
    return true;
}

// ============================================================================================
// 2.4 live pass B (click-to-load, network safety):
//   {"cmd":"browser.capture","on":true}   while on, QDesktopServices' http and https handler is this driver: an
//                                   Open in browser is logged ("browser call captured: <address>") and no browser
//                                   opens; "on":false gives the links back to Windows
//   {"cmd":"stall.start"} ... {"cmd":"stall.stop"}   a 10 ms timer measures the event loop's gaps between them
//                                   (the longest one, and how many were over 100, 250 and 1000 ms): a freeze shows
// ============================================================================================

bool SelfTest::runPart8(const QString& cmd, const QJsonObject& c, bool* handled)
{
    *handled = true;
    if (cmd == QLatin1String("browser.capture")) {
        const bool on = c.value(QString::fromLatin1("on")).toBool(true);
        m_browserCapture = on; // 2.7.5: link.click needs it
        for (const char* scheme : {"https", "http"}) {
            if (on)
                QDesktopServices::setUrlHandler(QString::fromLatin1(scheme), this, "capturedUrl");
            else
                QDesktopServices::unsetUrlHandler(QString::fromLatin1(scheme));
        }
        say(QString::fromLatin1("browser.capture: %1").arg(on ? QString::fromLatin1("on (no browser opens)") : QString::fromLatin1("off")));
        return true;
    }
    if (cmd == QLatin1String("stall.start")) {
        delete m_stall;
        m_stall = new QTimer(this);
        m_stall->setTimerType(Qt::PreciseTimer);
        m_stall->setInterval(10);
        m_stallStart = QDateTime::currentMSecsSinceEpoch();
        m_stallLast  = m_stallStart;
        m_stallMax   = 0;
        m_stallMaxAt = 0;
        m_stallTicks = 0;
        std::fill(std::begin(m_stallOver), std::end(m_stallOver), 0);
        connect(m_stall, &QTimer::timeout, this, [this] {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            const qint64 gap = now - m_stallLast;
            m_stallLast      = now;
            ++m_stallTicks;
            if (gap > m_stallMax) {
                m_stallMax   = gap;
                m_stallMaxAt = now - m_stallStart;
            }
            m_stallOver[0] += gap > 100 ? 1 : 0;
            m_stallOver[1] += gap > 250 ? 1 : 0;
            m_stallOver[2] += gap > 1000 ? 1 : 0;
        });
        m_stall->start();
        say(QString::fromLatin1("stall.start: measuring"));
        return true;
    }
    if (cmd == QLatin1String("stall.stop")) {
        if (!m_stall) {
            say(QString::fromLatin1("stall.stop: not measuring"));
            return true;
        }
        const qint64 now  = QDateTime::currentMSecsSinceEpoch();
        const qint64 tail = now - m_stallLast; // a gap still open now counts too
        if (tail > m_stallMax) {
            m_stallMax   = tail;
            m_stallMaxAt = now - m_stallStart;
        }
        delete m_stall;
        m_stall = nullptr;
        say(QString::fromLatin1("stall.stop: %1 ms, %2 ticks, longest gap %3 ms (at +%4 ms), gaps over 100 ms %5, over 250 ms %6, over 1000 ms %7")
                .arg(now - m_stallStart)
                .arg(m_stallTicks)
                .arg(m_stallMax)
                .arg(m_stallMaxAt)
                .arg(m_stallOver[0])
                .arg(m_stallOver[1])
                .arg(m_stallOver[2]));
        return true;
    }
    *handled = false;
    return true;
}

void SelfTest::capturedUrl(const QUrl& url)
{
    say(QString::fromLatin1("browser call captured: %1").arg(url.toString(QUrl::FullyEncoded)));
}

#endif
