// TeamSpeak 3 plugin entry points. Everything heavy lives in Core / ChatIntegration;
// this file only adapts the C API and moves work onto the Qt GUI thread.

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QPointer>
#include <QRegularExpression>
#include <QScreen> // 2.5 zoom: the start-up line
#include <QTextBrowser> // chatpolls.h keeps QPointers to the chats
#include <QThread>
#include <QTimer>
#include <QVector>

#include <cstdlib>
#include <cstring>

#include "accessgroup.h" // 2.2 servergroup
#include "appearancesection.h" // 2.7 dark mode: Settings → Chat → Appearance
#ifdef TSMEDIA_TESTHOOKS
#include "autolink.h" // 2.7.5 live: the textmsg log of messages with a bare web address
#endif
#include "chatintegration.h"
#include "chatlayout.h"        // chat redesign: avatars
#include "chatlayoutsection.h" // chat redesign
#include "chattextsection.h"   // 2.7 F3: Text size and colors
#include "chatcolors.h"        // 2.7 F6: the colour preview (the Join)
#include "chatzoom.h"          // 2.7 F5: the zoom row without a chat (the Join)
#include "chatpolls.h"         // 2.3 poll: /tsmedia poll
#include "composesettings.h" // 2.2 compose
#include "compresssettings.h" // 2.4 compress
#include "core.h"
#include "darkmode.h" // 2.7 dark mode
#include "datasaver.h" // 2.2 per-server settings
#include "diagnosticscollect.h" // 2.2 diagnostics
#include "diagnosticsdialog.h"  // 2.2 diagnostics
#include "emojidata.h"          // 2.2 emoji
#include "emojiprefs.h"         // 2.2 emoji
#include "emojirender.h"        // 2.2 emoji
#include "emojisection.h"       // 2.2 emoji
#include "fileverify.h"         // 2.2 sha: its diagnostics section
#include "giflibrary.h"         // 2.5 GIFs: the emoji picker's GIFs tab
#include "linkpreview/senderpipeline.h" // 2.5 GIFs: our own links' local results
#include "i18n.h"
#include "inlinemedia.h"
#include "chatlinkpreviews.h"   // 2.4 link previews: the chat's cards get the hub's store
#include "linkpreview/lphub.h" // 2.4 link previews: our own messages with web links
#include "music/musiccontroller.h" // 2.3 live music
#include "music/musicengine.h"     // 2.3 live music: TeamSpeak's audio callbacks
#include "ownedtimer.h"
#include "peerhub.h"        // 2.2 protocol
#include "pluginlog.h"
#include "previewrenderer.h"
#include "privacysection.h" // 2.2 protocol
#include "proxy/control.h"  // 2.6 chat proxy
#include "proxy/proxycommands.h" // 2.6 chat proxy: the Plugins menu pair, the hotkey, /tsmedia proxy
#include "proxy/proxydiag.h"     // 2.6 chat proxy: its diagnostic info section
#include "proxy/proxytexts.h"
#include "proxy/proxyui.h"       // 2.6 chat proxy: the Chat proxy window
#include "settings.h"
#include "settingsdialog.h"
#include "spoilersection.h" // 2.2 spoiler
#include "ts3api.h"
#include "update/updateinstaller.h" // 2.2 updater
#include "update/updater.h"         // 2.2 updater
#include "version.h"
#include "video/mfvideo.h"
#include "voicecontroller.h" // 2.2 voice
#ifdef TSMEDIA_TESTHOOKS
#include <QElapsedTimer>
#include <QImage>  // 2.7.1 live test: the pictures left after unload
#include <QPixmap>
#include <QUrl>
#include <QTextBlock>    // 2.3.1 live test: the chats after the chat layer went
#include <QTextDocument>
#include <QTextFrame>
#include "layoutdoc.h"
#include "linkpreview/linkdoc.h"   // 2.4 live pass B: link slots left after unload
#include "linkpreview/lpmessage.h" // 2.4 live pass A: the sender's identity hash of a message
#include <QScrollBar>              // 2.4 live pass B: the reader's place at unload

#include "selftest.h" // test builds: the scripted live-test driver
void selfTestMusicShutdown(); // 2.3 live music (selftestmusic.cpp)
// 2.3 live pass B (selftestmusic.cpp, TeamSpeak's audio threads): the capture guard (a test build never sends
// a real microphone: only the custom test device's sound goes out) and what was sent, heard and who talked.
void selfTestCapturePre(uint64 sch, short* samples, int sampleCount, int channels, int* edited);
void selfTestCapturePost(uint64 sch, const short* samples, int sampleCount, int channels, const int* edited);
void selfTestPlaybackVoice(uint64 sch, anyID client, const short* samples, int sampleCount, int channels);
void selfTestTalkStatus(uint64 sch, int status, anyID client);

// 2.7.1 live test (dark mode): TS Media's pictures left in a chat once the chat layer is gone (images named "tsmedia:"
// with a picture), how many have pixels of a card drawn for a dark chat (previewrenderer's #2b2d31 and #232428: on a light
// chat a leftover of dark mode) and of dark mode's accent (within 6 of #d97757).
QString picturesLeft(QTextDocument* doc)
{
    QStringList names;
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat f = it.fragment().charFormat();
            if (f.isImageFormat() && f.toImageFormat().name().startsWith(QLatin1String("tsmedia:")) && !names.contains(f.toImageFormat().name()))
                names << f.toImageFormat().name();
        }
    }
    int pictures = 0, dark = 0, accent = 0;
    for (const QString& name : qAsConst(names)) {
        const QVariant v = doc->resource(QTextDocument::ImageResource, QUrl(name));
        QImage         img = v.userType() == QMetaType::QPixmap ? qvariant_cast<QPixmap>(v).toImage() : qvariant_cast<QImage>(v);
        if (img.width() <= 1 || img.height() <= 1)
            continue;
        ++pictures;
        img        = img.convertToFormat(QImage::Format_ARGB32);
        bool d = false, a = false;
        for (int y = 0; y < img.height(); ++y) {
            const QRgb* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
            for (int x = 0; x < img.width(); ++x) {
                const QRgb px = line[x] & 0xffffffu;
                d             = d || px == 0x2b2d31u || px == 0x232428u;
                a             = a || (qAlpha(line[x]) == 255 && qAbs(qRed(px) - 0xd9) <= 6 && qAbs(qGreen(px) - 0x77) <= 6 && qAbs(qBlue(px) - 0x57) <= 6);
            }
        }
        dark += d ? 1 : 0;
        accent += a ? 1 : 0;
    }
    return QString::fromLatin1("pictures %1 (drawn for the dark look %2, theme accent %3)").arg(pictures).arg(dark).arg(accent);
}
#endif

#define PLUGIN_API_VERSION 26
#define TS3_EXPORT extern "C" __declspec(dllexport)

namespace {

QPointer<Core>              g_core;
QPointer<ChatIntegration>   g_chat;
QPointer<SettingsDialog>    g_settings;
QPointer<upd::Updater>      g_updater;                 // 2.2 updater
QPointer<AccessGroup>       g_access;                  // 2.2 servergroup
QPointer<DiagnosticsDialog> g_diagnostics;             // 2.2 diagnostics
QPointer<PeerHub>           g_peers;                   // 2.2 protocol: presence and reactions
QPointer<MusicController>   g_music;                   // 2.3 live music
QPointer<GifLibrary>        g_gifs;                    // 2.5 GIFs: the emoji picker's GIFs tab
QPointer<DarkMode>          g_dark;                    // 2.7 dark mode
bool                        g_mediaFoundation = false; // mf::startup() succeeded (GUI thread only)

// Explicit values: each feature owns its ids, and existing ones stay stable.
enum MenuId {
    MenuSend            = 1,
    MenuSettings        = 2,
    MenuCache           = 3,
    MenuUpdate          = 4,  // 2.2 updater (official builds only)
    MenuPauseDownloads  = 5,  // 2.2 data saver
    MenuResumeDownloads = 6,  // 2.2 data saver
    MenuVoice           = 7,  // 2.2 voice: Record voice message… (enabled while connected)
    MenuProxyOn         = proxy::commands::kMenuOn,  // 2.6 chat proxy: Turn on chat proxy (8, enabled while off)
    MenuProxyOff        = proxy::commands::kMenuOff, // 2.6 chat proxy: Turn off chat proxy (9, enabled while on)
    MenuDarkOn          = 10, // 2.7 dark mode: Turn on dark mode (enabled while off)
    MenuDarkOff         = 11, // 2.7 dark mode: Turn off dark mode (enabled while on)
    MenuGiveAccess      = 20, // 2.2 servergroup: client context menu (AccessGroup greys them)
    MenuRemoveAccess    = 21, // 2.2 servergroup
};

template <typename Fn>
void onGuiThread(Fn&& fn)
{
    if (g_core)
        QMetaObject::invokeMethod(g_core.data(), std::forward<Fn>(fn), Qt::QueuedConnection);
}

QString str(const char* s)
{
    return s ? QString::fromUtf8(s) : QString();
}

// Copies UTF-8 text into a fixed TeamSpeak buffer without cutting a multi-byte character in half.
void copyText(char* dst, size_t size, const QString& text)
{
    QByteArray utf8 = text.toUtf8();
    if (static_cast<size_t>(utf8.size()) >= size) {
        int cut = static_cast<int>(size) - 1;
        while (cut > 0 && (static_cast<unsigned char>(utf8.at(cut)) & 0xC0) == 0x80)
            --cut;
        utf8.truncate(cut);
    }
    memcpy(dst, utf8.constData(), static_cast<size_t>(utf8.size()));
    dst[utf8.size()] = '\0';
}

void updateMenus();

// 2.7 dark mode (design_dark 3.2): the one way it changes (the Settings switch, the Plugins menu pair, the hotkey): saved
// at once and applied at once (a running load hold of a chat ends first, like setChatZoom does).
void setDarkMode(bool on)
{
    if (g_chat)
        g_chat->endLoadHolds();
    Settings::instance().darkMode = on;
    Settings::instance().save();
    if (g_dark)
        g_dark->setEnabled(on);
    updateMenus();
}

void showSettings(QWidget* parent)
{
    if (!g_core)
        return;
    if (g_settings) {
        g_settings->raise();
        g_settings->activateWindow();
        return;
    }
    // Heap allocated and non-blocking so plugin shutdown can always close it.
    auto* dialog = new SettingsDialog(g_core, parent ? parent : (g_chat ? g_chat->mainWindow() : nullptr));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    // 2.7 F3: the pages of the sidebar (design_settings 2): Sending gets Dropping files, then Videos (the note stays last);
    // Receiving & playback the Spoilers card (Media cache stays last); Privacy heads its page above the Chat proxy;
    // the chat layout heads the Chat page, above Text size and colors.
    dialog->addSection(SettingsDialog::Tab::Sending, new ComposeSettingsSection(dialog)); // 2.2 compose
    dialog->addSection(SettingsDialog::Tab::ReceivingPlayback, new SpoilerSection(dialog)); // 2.2 spoiler
    dialog->addSection(SettingsDialog::Tab::Privacy, new PrivacySection, true); // 2.2 protocol: Privacy above the Chat proxy
    dialog->addSection(SettingsDialog::Tab::LinkPreviews, new LinkPreviewsSection); // 2.4 link previews (2.7: a page of its own)
    dialog->addSection(SettingsDialog::Tab::Sending, new CompressSettingsSection(dialog, g_core)); // 2.4 compress
    dialog->addSection(SettingsDialog::Tab::EmojiGifs, new EmojiSection(dialog));         // 2.2 emoji
    dialog->addSection(SettingsDialog::Tab::Chat, new ChatLayoutSection(dialog), true); // chat redesign: at the top
    // 2.7 dark mode: Appearance heads the Chat page, above the chat layout (design_dark 3.1); its switch acts at once and
    // mirrors the Plugins menu pair and the hotkey while the window is open.
    {
        auto* appearance = new AppearanceSection(dialog, [](bool on) { setDarkMode(on); });
        dialog->addSection(SettingsDialog::Tab::Chat, appearance, true);
        if (g_dark)
            QObject::connect(g_dark, &DarkMode::enabledChanged, appearance, &AppearanceSection::refresh);
    }
    // 2.7 F3/F5/F6: Text size and colors, joined to the chat (design 8.2 J1/J2): the zoom row reads and sets the one
    // chat zoom (it acts at once, like Ctrl + wheel), and the preview shows the visible chat's background with the colours
    // TS Media's lines will really be printed in. The dialog is deleted before g_chat at shutdown; without g_chat the row
    // shows the saved value and changes nothing.
    {
        ChatTextHooks hooks;
        hooks.zoomTenths    = [] { return g_chat ? g_chat->chatZoom() : chatzoom::clampTenths(Settings::instance().chatZoom); };
        hooks.zoomPercent   = [] {
            return g_chat ? g_chat->chatZoomPercent() : chatzoom::percentOf(Settings::instance().chatZoom, chatzoom::kDefaultBasePoints);
        };
        hooks.setZoomTenths = [](int tenths) {
            if (g_chat)
                g_chat->setChatZoom(tenths);
        };
        hooks.linePreview   = [](const QString& choice) {
            const chatcolors::Colors     chat  = g_chat ? g_chat->visibleChatColors() : chatcolors::teamSpeakLight();
            const chatcolors::LineColors lines = chatcolors::lineColors(chat, choice);
            return LinePreviewColors{chat.base, chat.text, QColor(lines.accent), QColor(lines.warning)};
        };
        auto* section = new ChatTextSection(dialog, std::move(hooks));
        dialog->addSection(SettingsDialog::Tab::Chat, section);
        if (g_chat)
            QObject::connect(g_chat, &ChatIntegration::chatZoomChanged, section, &ChatTextSection::refreshZoom);
        // 2.7 dark mode (review fix): the preview below the switch follows it once the whole theme is in place, and again
        // once the chat's colours settled (its background is sampled a turn later).
        if (g_dark)
            QObject::connect(g_dark, &DarkMode::enabledChanged, section, &ChatTextSection::refreshColors);
        if (g_chat)
            QObject::connect(g_chat, &ChatIntegration::chatColorsChanged, section, &ChatTextSection::refreshColors);
    }
    QObject::connect(dialog, &SettingsDialog::settingsChanged, dialog, [] {
        if (g_peers)
            g_peers->applySettings(); // 2.2 protocol: HELLO or BYE when presence was switched
        if (g_core) {
            g_core->applyCacheLimit();    // a lower limit counts now, not after the next download
            g_core->onDataSaverChanged(); // 2.2 data saver: may stop or release automatic downloads
            g_core->spoilerSettingChanged(); // 2.2 spoiler: an open viewer follows "without blurring" too
        }
        if (g_chat)
            g_chat->refreshAll();
        updateMenus(); // 2.2 data saver: the Pause / Resume pair
    });
    g_settings = dialog;
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

// 2.2 diagnostics: one "Diagnostic info" window (/tsmedia diag, Settings → About & updates → Diagnostic info…). Owned
// by TeamSpeak's main window, so it stays open when the settings close.
void showDiagnostics(QWidget* parent)
{
    if (!g_core)
        return;
    if (g_diagnostics) {
        g_diagnostics->raise();
        g_diagnostics->activateWindow();
        return;
    }
    diag::Environment env;
    env.core                   = g_core;
    env.chat                   = g_chat;
    env.mediaFoundationStarted = g_mediaFoundation;
    env.pluginApi              = PLUGIN_API_VERSION;
    QWidget* owner             = g_chat && g_chat->mainWindow() ? g_chat->mainWindow() : parent;
    auto*    dialog            = new DiagnosticsDialog(env, owner); // deletes itself on close
    g_diagnostics              = dialog;
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

// One line per command. Only the first line carries the plugin's name (printInfo adds it); "debug"
// is for bug reports and not listed.
void printHelp(uint64 sch)
{
    ts3::printInfo(sch, i18n::t(TSMEDIA_VERSION " — commands:"));
    const char* const commands[] = {
        "[b]/tsmedia send[/b] — choose files to send to this chat (opens the send window)",
        "[b]/tsmedia voice[/b] — record a voice message for this chat", // 2.2 voice
        "[b]/tsmedia poll[/b] — post an anonymous poll to your channel", // 2.3 poll
        "[b]/tsmedia music[/b] — play a music file to your channel (pause, play, stop: the playing one)", // 2.3 live music
        "[b]/tsmedia cancel[/b] — cancel all running uploads",
        "[b]/tsmedia settings[/b] — open the settings",
        "[b]/tsmedia cache[/b] — open the media cache folder",
        "[b]/tsmedia update[/b] — check for a new version", // 2.2 updater (official builds only)
        "[b]/tsmedia datasaver[/b] on | off | default — pause or resume automatic downloads on this server", // 2.2 data saver
        "[b]/tsmedia proxy[/b] on | off — turn the chat proxy for link previews, the YouTube player and update checks on or off", // 2.6
        "[b]/tsmedia diag[/b] — copy diagnostic info for a bug report", // 2.2 diagnostics
        "[b]/tsmedia help[/b] — show this list",
    };
    for (const char* line : commands) {
        if (!upd::Updater::builtIn() && strstr(line, "/tsmedia update")) // 2.2 updater
            continue;
        ts3::print(sch, i18n::t(line));
    }
    ts3::print(sch, i18n::t("Tip: drop files on the chat to send them (hold Shift to skip), or copy files or a screenshot and press Ctrl+V in the chat input."));
    ts3::print(sch, i18n::t("Tip: right-click a message and choose Reply, or press Alt+Up in the chat input to reply to the last one.")); // 2.2 reply
}

// "/tsmedia cancel" and its hotkey: the keyboard way to stop sending (the toast never takes the focus).
void cancelUploads(uint64 sch)
{
    if (!g_core)
        return;
    // Also files that are uploaded but whose message still waits for earlier ones: once those are
    // canceled, nothing may be posted after all.
    int canceled = 0;
    for (int id : g_core->uploadIds()) {
        const UploadJob* job = g_core->upload(id);
        if (job && job->background)
            continue; // 2.4 link previews: not the user's sends (the pipeline stops its own)
        if (g_core->canCancelUpload(id)) {
            g_core->cancelUpload(id);
            ++canceled;
        }
    }
    const uint64 where = sch ? sch : ts3::currentConnection();
    if (canceled == 0)
        ts3::printInfo(where, i18n::t("No uploads are running."));
    else if (canceled == 1)
        ts3::printInfo(where, i18n::t("Canceled 1 upload."));
    else
        ts3::printInfo(where, i18n::t("Canceled %1 uploads.").arg(canceled));
}

// 2.2 updater: uploads a TeamSpeak restart would cancel. Posting too: the file is on the server, but
// its chat message may still wait (for earlier files, the album, or the flood governor) and would never
// be sent.
int runningUploads()
{
    int running = 0;
    if (g_core) {
        for (int id : g_core->uploadIds()) {
            const UploadJob* job = g_core->upload(id);
            if (job && !job->background // 2.4 link previews: a preview may be lost, a send may not
                && (job->state == UploadState::Preparing || job->state == UploadState::Compressing || job->state == UploadState::Uploading
                    || job->state == UploadState::Posting))
                ++running;
        }
    }
    return running;
}

// "Send files to chat…" is only offered while the current server tab is connected.
void updateMenus()
{
    if (!ts3::funcs.setPluginMenuEnabled || ts3::pluginId.isEmpty())
        return;
    const QByteArray id = ts3::pluginId.toUtf8();
    ts3::funcs.setPluginMenuEnabled(id.constData(), MenuSend, ts3::isConnected(ts3::currentConnection()) ? 1 : 0);
    ts3::funcs.setPluginMenuEnabled(id.constData(), MenuVoice, ts3::isConnected(ts3::currentConnection()) ? 1 : 0); // 2.2 voice
    datasaver::updateMenu(MenuPauseDownloads, MenuResumeDownloads); // 2.2 data saver
    proxy::commands::updateMenu();                                  // 2.6 chat proxy: which of the pair is enabled
    const bool dark = Settings::instance().darkMode;                // 2.7 dark mode: exactly one of the pair
    ts3::funcs.setPluginMenuEnabled(id.constData(), MenuDarkOn, dark ? 0 : 1);
    ts3::funcs.setPluginMenuEnabled(id.constData(), MenuDarkOff, dark ? 1 : 0);
}

// 2.2 per-server settings: after the Plugins menu or a command changed a server's data saver.
void serverSettingsChanged()
{
    if (g_core)
        g_core->onDataSaverChanged();
    if (g_chat && g_chat->linkPreviews())
        g_chat->linkPreviews()->limitsChanged(); // 2.4 auto-load: a link's automatic load stops there too
    updateMenus();
    if (g_settings)
        g_settings->reloadServers(); // rows not edited in an open dialog show the new value
}

// 2.2 voice: the recorder for the visible chat (menu, command; the chat input's mic button goes to it
// directly). 2.2.1: no hotkey any more.
void recordVoice(VoiceController::Origin origin)
{
    if (!g_chat || !g_chat->voice())
        return;
    g_chat->voice()->start(origin);
}

#ifdef TSMEDIA_TESTHOOKS
bool isLocalServer(uint64 sch)
{
    QString host;
    quint16 port = 0;
    return ts3::getServerAddress(sch, &host, &port)
        && (host == QLatin1String("127.0.0.1") || host == QLatin1String("localhost") || host == QLatin1String("::1"));
}

// Reads and deletes <data dir>/<name>. False if there is no such trigger file.
bool takeTrigger(const QString& name, QString* content)
{
    QFile trigger(ts3::dataDir() + QLatin1Char('/') + name);
    if (!trigger.open(QIODevice::ReadOnly))
        return false;
    if (content)
        *content = QString::fromUtf8(trigger.readAll());
    trigger.close();
    trigger.remove();
    return true;
}

// <data dir>/selftest_options.txt containing "quiet": TeamSpeak's sound pack and the microphone are
// muted on localhost connections (runtime values only: TeamSpeak's profile is not changed).
void quietLocalConnection(uint64 sch)
{
    QFile options(ts3::dataDir() + QStringLiteral("/selftest_options.txt"));
    const QString optionText = options.open(QIODevice::ReadOnly) ? QString::fromUtf8(options.readAll()) : QString();
    if (!optionText.contains(QLatin1String("quiet"), Qt::CaseInsensitive))
        return;
    if (!isLocalServer(sch))
        return;
    // "nocapture" as well: TeamSpeak's capture device is closed and voice deactivated on this connection
    // (unattended runs never pick up the room; voice messages use the fake capture, selftest_voice.txt).
    if (optionText.contains(QLatin1String("nocapture"), Qt::CaseInsensitive)) {
        unsigned deactivated = 1u;
        if (ts3::funcs.setClientSelfVariableAsInt && ts3::funcs.flushClientSelfUpdates) {
            deactivated = ts3::funcs.setClientSelfVariableAsInt(sch, CLIENT_INPUT_DEACTIVATED, 1);
            ts3::funcs.flushClientSelfUpdates(sch, nullptr);
        }
        const unsigned closed = ts3::funcs.closeCaptureDevice ? ts3::funcs.closeCaptureDevice(sch) : 1u;
        ts3::log(QStringLiteral("[test] nocapture: input deactivated (error %1), capture device closed (error %2)").arg(deactivated).arg(closed));
    }
    float before = 0.0f;
    if (ts3::funcs.getPlaybackConfigValueAsFloat)
        ts3::funcs.getPlaybackConfigValueAsFloat(sch, "volume_factor_wave", &before);
    // TeamSpeak keeps it in dB (its profile has VolumeFactorWaveDb); -60 is far below hearing.
    const unsigned waveError = ts3::funcs.setPlaybackConfigValue ? ts3::funcs.setPlaybackConfigValue(sch, "volume_factor_wave", "-60") : 1u;
    float after = 0.0f;
    if (ts3::funcs.getPlaybackConfigValueAsFloat)
        ts3::funcs.getPlaybackConfigValueAsFloat(sch, "volume_factor_wave", &after);
    unsigned micError = 1u;
    if (ts3::funcs.setClientSelfVariableAsInt && ts3::funcs.flushClientSelfUpdates) {
        micError = ts3::funcs.setClientSelfVariableAsInt(sch, CLIENT_INPUT_MUTED, 1);
        ts3::funcs.flushClientSelfUpdates(sch, nullptr);
    }
    ts3::log(QStringLiteral("[test] quiet: wave volume %1 -> %2 (error %3), microphone muted (error %4)").arg(before).arg(after).arg(waveError).arg(micError));
}

// <data dir>/selftest_upload.txt names files to upload to the channel after connecting to a
// localhost server.
void selfTestUpload(uint64 sch)
{
    QString content;
    if (!takeTrigger(QStringLiteral("selftest_upload.txt"), &content))
        return;
    if (!isLocalServer(sch)) {
        ts3::log(QStringLiteral("[test] self-test upload skipped: not a localhost server"));
        return;
    }
    QStringList paths;
    for (const QString& f : content.split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts)) {
        if (!f.trimmed().isEmpty())
            paths << f.trimmed();
    }
    ts3::log(QStringLiteral("[test] self-test upload of ") + paths.join(QStringLiteral(", ")));
    ChatTarget target;
    target.sch = sch;
    if (g_core)
        g_core->uploadFiles(paths, target);
}

// <data dir>/selftest_play.txt: presses play on the most recent video of this server's chat.
// Retries for a while when no video has shown up yet (e.g. the self-test upload is still running).
void selfTestPlay(uint64 sch, int attempt)
{
    if (!g_core || !g_chat || !g_chat->media())
        return;
    const QString     serverUid = ts3::serverUid(sch);
    const QStringList keys      = g_core->keys();
    for (int i = keys.size() - 1; i >= 0; --i) {
        const MediaEntry* e = g_core->entry(keys.at(i));
        if (!e || e->kind != MediaKind::Video || (!serverUid.isEmpty() && e->link.serverUid != serverUid))
            continue;
        ts3::log(QStringLiteral("[test] self-test play: %1 (%2)").arg(e->link.fileName, keys.at(i)));
        g_chat->media()->click(keys.at(i), VideoZone::Body, 0.0);
        return;
    }
    if (attempt >= 15) {
        ts3::log(QStringLiteral("[test] self-test play: no video found in the chat"));
        return;
    }
    ts3::log(QStringLiteral("[test] self-test play: waiting for a video (attempt %1)").arg(attempt + 1));
    singleShotOwned(2000, g_core.data(), [sch, attempt] { selfTestPlay(sch, attempt + 1); });
}

// 2.2 voice: <data dir>/selftest_voice.txt ("<ms>[;send][;silence][;unplug@<ms>]") records a voice
// message from generated sound (FakeCapture, never the microphone) in the visible chat.
void selfTestVoice(uint64 sch)
{
    QString content;
    if (!takeTrigger(QStringLiteral("selftest_voice.txt"), &content))
        return;
    if (!isLocalServer(sch)) {
        ts3::log("[test] self-test voice skipped: not a localhost server");
        return;
    }
    QFile fake(ts3::dataDir() + QStringLiteral("/voice_fake.txt"));
    if (fake.open(QIODevice::WriteOnly | QIODevice::Truncate))
        fake.write(content.trimmed().toUtf8());
    fake.close();
    recordVoice(VoiceController::Origin::Command);
}
#endif

} // namespace

// ============================================================================================
// Required functions
// ============================================================================================

TS3_EXPORT const char* ts3plugin_name()
{
    return TSMEDIA_NAME;
}

TS3_EXPORT const char* ts3plugin_version()
{
    return TSMEDIA_VERSION;
}

TS3_EXPORT int ts3plugin_apiVersion()
{
    return PLUGIN_API_VERSION;
}

TS3_EXPORT const char* ts3plugin_author()
{
    return TSMEDIA_AUTHOR;
}

TS3_EXPORT const char* ts3plugin_description()
{
    return TSMEDIA_DESCRIPTION;
}

TS3_EXPORT void ts3plugin_setFunctionPointers(const struct TS3Functions funcs)
{
    ts3::funcs = funcs;
}

TS3_EXPORT int ts3plugin_init()
{
    if (!qApp)
        return 1;

    plog::start(ts3::dataDir() + QStringLiteral("/logs")); // 2.2 foundation: the plugin log file, before anything logs
    // 2.2 updater: before anything else, a just-updated version whose previous start never finished
    // (a crash in init) puts the previous version back; returning 1 makes TeamSpeak unload it.
    if (upd::bootGuard(upd::Layout::forRunningPlugin(ts3::dataDir()), upd::Version::parse(QString::fromLatin1(TSMEDIA_VERSION))) == upd::BootGuard::RolledBack) {
        ts3::log(QString::fromLatin1("[update] " TSMEDIA_VERSION " didn't start last time: the previous version was restored"), LogLevel_WARNING);
        plog::shutdown(); // TeamSpeak unloads the DLL without calling ts3plugin_shutdown
        return 1;
    }
#ifdef TSMEDIA_TESTHOOKS
    // 2.2 updater rollback tests (test builds only): <data>/selftest_init_fail.txt makes this start fail
    // (init returns 1), selftest_init_crash.txt makes it crash. Each trigger is used once.
    if (takeTrigger(QString::fromLatin1("selftest_init_fail.txt"), nullptr)) {
        ts3::log(QString::fromLatin1("[test] init fails on purpose"), LogLevel_WARNING);
        plog::shutdown();
        return 1;
    }
    if (takeTrigger(QString::fromLatin1("selftest_init_crash.txt"), nullptr)) {
        ts3::log(QString::fromLatin1("[test] init crashes on purpose"), LogLevel_WARNING);
        *static_cast<volatile int*>(nullptr) = 0;
    }
#endif

    Settings::instance().load();
    // 2.6 chat proxy: the refusing route snapshot (statics of an earlier load reset); Control publishes the real one
    // below, before the first Fetcher or the updater exists.
    proxy::init();

    // 2.7 dark mode (design_dark 1.8): before the chat, so the first paint after a load is dark. The queued call is posted to
    // g_dark itself (freed with it if the plugin goes first).
    g_dark = new DarkMode;
    if (QThread::currentThread() != qApp->thread()) {
        g_dark->moveToThread(qApp->thread());
        QMetaObject::invokeMethod(
            g_dark.data(),
            [] {
                if (g_dark)
                    g_dark->setEnabled(Settings::instance().darkMode);
            },
            Qt::QueuedConnection);
    } else {
        g_dark->setEnabled(Settings::instance().darkMode); // synchronous: no light frame after a reload
    }

    auto* core = new Core;
    auto* chat = new ChatIntegration(core);
    if (QThread::currentThread() != qApp->thread()) {
        core->moveToThread(qApp->thread());
        chat->moveToThread(qApp->thread());
    }
    g_core = core;
    g_chat = chat;

    // 2.2 servergroup: Settings → Servers → Server access and the Give / Remove TS Media chat access menu items
    g_access = new AccessGroup(MenuGiveAccess, MenuRemoveAccess);
    if (QThread::currentThread() != qApp->thread())
        g_access->moveToThread(qApp->thread());

    QMetaObject::invokeMethod(core, [core, chat] {
        diag::startSessionStats(core);              // 2.2 diagnostics: counts from the start (a child of core)
        diag::setDialogOpener(&showDiagnostics);    // 2.2 diagnostics: Settings → About & updates → Diagnostic info…
        // 2.2 diagnostics: recent lines from the plugin log (names marked, so they can be left out).
        // Called on the dialog's worker thread; plog is thread-safe.
        diag::setLogTailProvider([](int maxLines) {
            const QStringList all = plog::tail(100000); // at most two files of 256 KB
            return diag::pluginLogTail(all.mid(qMax(0, all.size() - maxLines)), all.size());
        });
        g_mediaFoundation = mf::startup();
        if (!g_mediaFoundation)
            ts3::log("Media Foundation is not available: videos can't be played inside the chat", LogLevel_WARNING);
        // 2.6 chat proxy: the saved route (the bridge when the chat proxy is on), published before any web request. Its
        // window opens from a turn on with nothing saved (menu, command, card) and the notices' Proxy settings link; the
        // Plugins menu pair follows every route change.
        proxy::Control::instance()->start();
        proxy::Control::instance()->setWindowOpener([](proxy::Control::WindowRequest request) {
            proxy::ui::showProxyWindow(g_chat ? g_chat->mainWindow() : nullptr,
                                       request == proxy::Control::WindowRequest::SetUp ? proxy::ui::Request::SetUp : proxy::ui::Request::Open);
        });
        QObject::connect(proxy::Control::instance(), &proxy::Control::routeChanged, core, [] { updateMenus(); });
        core->start();
        // 2.2 protocol: after Core (its flood governors), before the chat (reaction rows). start()
        // registers the send window's presence line (compose::setPresenceLineFactory); prepareShutdown
        // and ~PeerHub clear it again.
        auto* peers = new PeerHub(core);
        g_peers     = peers;
        peers->start();
        // 2.2 sha and protocol: their sections of the diagnostic info (counts only; called on the GUI
        // thread while it is collected, and the dialog is closed before PeerHub goes at shutdown).
        // 2.3.2: with the connected servers' versions (a TeaSpeak server preallocates uploads).
        diag::addSectionProvider([]() -> diag::Section {
            return {fileverify::diagnosticsTitle(), fileverify::diagnosticLines() + (g_core ? g_core->serverCheckDiagnostics() : QStringList())};
        });
        diag::addSectionProvider([]() -> diag::Section {
            PeerHub* hub = PeerHub::instance();
            return hub ? diag::Section{PeerHub::diagnosticsTitle(), hub->diagnosticLines()} : diag::Section();
        });
        // 2.2 compression and voice: their sections too (GUI thread; both objects outlive the dialog).
        diag::addSectionProvider([]() -> diag::Section {
            return g_core ? diag::Section{Core::compressionDiagnosticsTitle(), g_core->compressionDiagnostics()} : diag::Section();
        });
        diag::addSectionProvider([]() -> diag::Section {
            VoiceController* voice = g_chat ? g_chat->voice() : nullptr;
            return voice ? diag::Section{VoiceController::diagnosticsTitle(), voice->diagnosticLines()} : diag::Section();
        });
        // 2.5 link previews: the switches, the LPX cap, what came and went, why slots are held (counts only).
        diag::addSectionProvider([]() -> diag::Section {
            ChatLinkPreviews* links = g_chat ? g_chat->linkPreviews() : nullptr;
            return links ? diag::Section{i18n::t("Link previews"), links->diagnosticLines()} : diag::Section();
        });
        // 2.6 chat proxy: the mode, where the proxy is, route health, the last Test and the bridge's counters (categories
        // only: never an address, a port, a login or the bridge's token; design 2.4). Nothing once proxy::shutdown() ran.
        diag::addSectionProvider([]() -> diag::Section {
            return proxy::Control::current() ? diag::Section{proxy::diagnosticsTitle(), proxy::currentDiagnosticLines()} : diag::Section();
        });
        // 2.2 emoji: the picker's recently used emoji and skin tone; the renderer in the diagnostic info.
        emoji::prefs::setFile(ts3::dataDir() + QLatin1String("/emoji.ini"));
        diag::addSectionProvider([]() -> diag::Section {
            const Settings&        s     = Settings::instance();
            const emoji::CacheInfo cache = emoji::cacheInfo();
            return diag::Section{i18n::t("Emoji"),
                                 {i18n::t("Renderer: %1").arg(emoji::engineDescription()), i18n::t("Emoji in the table: %1").arg(emoji::count()),
                                  i18n::t("HD emoji in the chat: %1; jumbo: %2; button: %3")
                                      .arg(s.hdEmoji ? i18n::t("on") : i18n::t("off"), s.jumboEmoji ? i18n::t("on") : i18n::t("off"),
                                           s.emojiButton ? i18n::t("on") : i18n::t("off")),
                                  i18n::t("Pictures cached: %1 (%2 KB), waiting: %3").arg(cache.entries).arg(cache.bytes / 1024).arg(cache.pending)}};
        });
        chat->start();
        // 2.7 dark mode: a new chat or a swapped document is themed (where the event filter didn't see it first). From now on
        // a toggle doesn't lay out hidden chats: each one's place waits for its Show (review fix; the load before this kept
        // them exact for the chat layer's own place keeping, and the shutdown does too).
        if (g_dark) {
            QObject::connect(chat, &ChatIntegration::chatsChanged, g_dark.data(), &DarkMode::checkDocuments);
            QObject::connect(g_dark.data(), &DarkMode::placesRestored, chat, &ChatIntegration::retakeScalePlaces);
            // 2.7.1: TeamSpeak's look changed (on, off, a skin taken over, the off of a Disable or Reload; never at Quit): the
            // chat layer draws its pictures for it at once (direct: inside dark mode's place bracket).
            QObject::connect(g_dark.data(), &DarkMode::themeChanged, chat, &ChatIntegration::themeChanged);
            g_dark->setDeferHiddenPlaces(true);
        }
        // 2.7 dark mode: on, off or paused, the sheet's size and scale, what it took over (counts only).
        diag::addSectionProvider([]() -> diag::Section {
            return g_dark ? diag::Section{i18n::t("Appearance"), g_dark->diagnosticLines()} : diag::Section();
        });
        // 2.4 link previews: the chat's cards show the senders' previews the hub accepted (link-previews.json), wait
        // for them (the peers' capability, the senders' LPNO) and show our own links from our pipeline's download.
        if (chat->linkPreviews() && peers->linkPreviews())
            chat->linkPreviews()->setHub(peers->linkPreviews(), peers->directory());
        // 2.5 GIFs: the list behind the picker's GIFs tab (<data>/gifs; outside the cache, so Clear cache keeps it). It
        // hears our own GIF links and uploads, and the local results of links (ours and the chat's loads); deleted after
        // PeerHub and before Core.
        g_gifs = new GifLibrary(core, ts3::dataDir() + QLatin1String("/gifs"));
        g_gifs->start();
        if (peers->linkPreviews() && peers->linkPreviews()->pipeline())
            g_gifs->watch(QObject::connect(peers->linkPreviews()->pipeline(), &linkpreview::SenderPipeline::ownLinkChanged, g_gifs.data(),
                                           &GifLibrary::onLinkLoaded, Qt::DirectConnection));
        if (chat->linkPreviews())
            g_gifs->watch(QObject::connect(chat->linkPreviews(), &ChatLinkPreviews::linkLoaded, g_gifs.data(), &GifLibrary::onLinkLoaded,
                                           Qt::DirectConnection));
        chat->setGifs(g_gifs);
        diag::addSectionProvider([]() -> diag::Section {
            return g_gifs ? diag::Section{i18n::t("GIFs"), g_gifs->diagnosticLines()} : diag::Section();
        });
        // 2.3 live music: the paperclip menu's "Live music", the bar above the chat input (after the chat).
        // Deleted early in ts3plugin_shutdown.
        g_music = new MusicController(MusicController::pluginHost());
        if (g_dark) // 2.7.1: the bar in the new look at once (deleted before dark mode at the unload)
            QObject::connect(g_dark.data(), &DarkMode::themeChanged, g_music.data(), &MusicController::refreshNow);
        diag::addSectionProvider([]() -> diag::Section {
            return g_music ? diag::Section{MusicController::diagnosticsTitle(), g_music->diagnosticLines()} : diag::Section();
        });
#ifdef TSMEDIA_TESTHOOKS
        // Test builds: selftest_script.txt (localhost servers only; a child of the chat, gone with it).
        new SelfTest(core, chat, SelfTest::Hooks{[] { showSettings(nullptr); }, []() -> QWidget* { return g_settings.data(); }}, chat);
#endif
        updateMenus();
        // 2.2 updater: this start counts as successful (started marker, applied -> done), then the
        // consent window / daily check are scheduled. Deleted first in ts3plugin_shutdown.
        g_updater = new upd::Updater(ts3::dataDir(), upd::Updater::Hooks{[] { return runningUploads(); }});
        g_updater->start();
        // 2.3.4 newer-version hint: a channel member's version (untrusted) goes to the updater (gone with
        // it), and the hint line's "Check for updates" link back to it (the handler is cleared before
        // the updater is deleted).
        QObject::connect(peers->directory(), &peers::PeerDirectory::versionSeen, g_updater.data(),
                         [](quint64 sch, peers::ClientId, const QString& version, bool inOwnChannel) {
                             if (g_updater)
                                 g_updater->notePeerVersion(sch, version, inOwnChannel);
                         });
        // 2.6 chat proxy: the notices' links first (their own nonce), then the updater's (design 1.5).
        chat->setOwnLinkHandler([](const QString& href, bool activate) {
            proxy::Control* control = proxy::Control::current();
            return (control && control->handleNoticeLink(href, activate)) || (g_updater && g_updater->handleHintLink(href, activate));
        });
        // 2.5 zoom: the display's scaling as TeamSpeak's Qt sees it (dpr 1 at every Windows scale unless Qt scales).
        const QScreen* screen = QGuiApplication::primaryScreen();
        ts3::log(QString::fromLatin1(TSMEDIA_NAME " " TSMEDIA_VERSION " loaded (dpr %1, logicalDpi %2)")
                     .arg(screen ? screen->devicePixelRatio() : 1.0)
                     .arg(screen ? screen->logicalDotsPerInchY() : 96.0));
    }, Qt::QueuedConnection);
    return 0;
}

TS3_EXPORT void ts3plugin_shutdown()
{
    // The order matters; each step may still use what the later ones delete:
    //   1. presence BYE and saved reactions; every link-preview fetch stopped (sender and chat)
    //   2. a voice recording (mic given back)
    //   3. compressions (transcode worker joined)
    //   4. diagnostics hooks, the updater
    //   5. our windows (viewer, settings, send window, editor)
    //   6. the chat (inline players), leftovers in TeamSpeak
    //   7. AccessGroup, PeerHub, then Core (its pools)
    //   8. Media Foundation, then the plugin log
    auto cleanup = [] {
#ifdef TSMEDIA_TESTHOOKS
        QElapsedTimer shutdownClock;
        shutdownClock.start();
        ts3::log(QStringLiteral("[test] shutdown: start"));
#endif
        // 2.2 protocol: BYE where we said hello (not waiting for an answer), reactions.json written.
        // 2.4 link previews: the sender pipeline stops with it (its fetch, worker and upload; link-previews.json).
        if (g_peers)
            g_peers->prepareShutdown();
        // 2.4 link previews: the chat's website fetches canceled and joined (the cards go with the chat below).
        if (g_chat && g_chat->linkPreviews())
            g_chat->linkPreviews()->prepareShutdown();
        // 2.5 GIFs: copies and decodes canceled and joined, the list written, every source let go.
        if (g_gifs)
            g_gifs->prepareShutdown();
#ifdef TSMEDIA_TESTHOOKS
        ts3::log(QStringLiteral("[test] shutdown: link previews stopped (sender and chat fetchers joined) at %1 ms").arg(shutdownClock.elapsed()));
#endif

        // 2.2 voice: a recording stops first: its capture or encode worker is joined and TeamSpeak's
        // microphone given back (MicGuard) while every connection is still there; its window goes too.
        if (g_chat && g_chat->voice())
            g_chat->voice()->shutdown();
        // 2.3 live music: TeamSpeak's audio callbacks detached, the decoder joined, a push-to-talk input it
        // kept open given back (the connections still exist), the bar out of TeamSpeak's layout, its
        // paperclip menu entry removed.
        delete g_music.data();
#ifdef TSMEDIA_TESTHOOKS
        selfTestMusicShutdown(); // a live test's custom sound devices: TeamSpeak's own ones back
#endif
        // 2.4 compress: running and queued transcodes are canceled and their worker joined before any
        // window, the chat or Core goes (~Core would do it too, last).
        if (g_core)
            g_core->stopCompressions();

        diag::setDialogOpener(nullptr); // 2.2 diagnostics (its window is closed below and waits for its worker)
        diag::setLogTailProvider(nullptr);
        // 2.2 updater: cancels a running check or download (waits at most 1 s; a job still in a network
        // read keeps the DLL pinned and ends on its own) and closes its windows. 2.3.4: the chat's link
        // handler goes first.
        if (g_chat)
            g_chat->setOwnLinkHandler(nullptr);
        delete g_updater.data();

        // Our windows must be gone before the DLL is unloaded. Deleting one window can delete
        // another (owned dialogs), hence the guarded second pass.
        QList<QPointer<QWidget>> windows;
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (w->objectName().startsWith(QLatin1String("tsmedia")))
                windows.append(w);
        }
        for (const QPointer<QWidget>& w : windows)
            delete w.data();
        // 2.6 chat proxy: the Test and Find workers joined and the bridge stopped (listener first, then tunnels; bounded),
        // after the Fetchers, the player and the updater are gone and before the chat.
        proxy::shutdown();
        // 2.7 dark mode (design_dark 1.9): on a Disable or Reload, TeamSpeak's skin back exactly, with every chat's place, while
        // the chat layer still exists (its modules see one more StyleChange; their timers die with them right after), and
        // before ~ChatIntegration writes the R-DEF-1 carry (it describes the chat in TeamSpeak's own colours). At TeamSpeak's
        // Quit (its main window no longer shown) only its hooks go (DarkMode::shutdown).
        // 2.7.1: TeamSpeak's Quit or not, decided once with dark mode's own test, for the chat layer too, before dark mode
        // goes: at Quit nothing of ours is drawn any more (dark mode on or off); on a Disable or Reload the pictures still
        // in an older look are drawn for TeamSpeak's look (dark mode's off right below, and ~ChatIntegration).
        if (g_chat)
            g_chat->beginUnload(g_dark ? g_dark->teamSpeakClosing() : QCoreApplication::closingDown());
        if (g_dark) {
            g_dark->shutdown();
            delete g_dark.data();
        }

#ifdef TSMEDIA_TESTHOOKS
        // 2.3.1 live test: what TeamSpeak's chats hold once the chat layer is gone (nothing of ours, its own margins).
        QList<QPointer<QTextBrowser>> chatsShown;
        if (g_chat && g_chat->mainWindow()) {
            for (QTextBrowser* tb : g_chat->mainWindow()->findChildren<QTextBrowser*>())
                chatsShown.append(tb);
        }
        // 2.4 live pass B: the reader's place in each shown chat before and after the chat layer goes.
        const auto placeOf = [](QTextBrowser* tb) {
            const QTextBlock top = tb->cursorForPosition(QPoint(0, 0)).block();
            return QString::fromLatin1("scroll %1/%2, top block %3 \"%4\"")
                .arg(tb->verticalScrollBar()->value())
                .arg(tb->verticalScrollBar()->maximum())
                .arg(top.blockNumber())
                .arg(top.text().left(32).replace(QChar(0xfffc), QLatin1Char('#')));
        };
        QStringList placesBefore;
        for (const QPointer<QTextBrowser>& tb : chatsShown)
            placesBefore << (tb && tb->isVisible() && !tb->document()->isEmpty() ? placeOf(tb) : QString());
#endif
        delete g_chat.data(); // destroys the inline players
#ifdef TSMEDIA_TESTHOOKS
        for (int i = 0; i < chatsShown.size(); ++i) {
            const QPointer<QTextBrowser>& tb  = chatsShown.at(i);
            QTextDocument*                doc = tb ? tb->document() : nullptr;
            if (!doc || doc->isEmpty())
                continue;
            int ours = 0, sides = 0, linkSlots = 0;
            for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
                ours += layoutdoc::hasOurs(b) ? 1 : 0;
                const QTextBlockFormat f = b.blockFormat();
                sides += f.leftMargin() != 0 || f.rightMargin() != 0 || f.textIndent() != 0 ? 1 : 0;
                for (auto it = b.begin(); !it.atEnd(); ++it) { // 2.4 link previews: a card, its media or line break left
                    const QTextCharFormat cf = it.fragment().charFormat();
                    linkSlots += linkdoc::carriesSlot(cf) || (cf.isImageFormat() && cf.toImageFormat().name().startsWith(linkdoc::cardPrefix())) ? 1 : 0;
                }
            }
            const QTextFrameFormat ff = doc->rootFrame()->frameFormat();
            ts3::log(QString::fromLatin1("[test] shutdown: chat %1 blocks, %2 with ours, %3 with side margins or indent; frame margin %4 top %5 bottom %6, end gap ours %7, link slots left %8")
                         .arg(doc->blockCount())
                         .arg(ours)
                         .arg(sides)
                         .arg(ff.margin())
                         .arg(ff.topMargin())
                         .arg(ff.bottomMargin())
                         .arg(layoutdoc::hasEndGap(doc) ? 1 : 0)
                         .arg(linkSlots));
            if (i < placesBefore.size() && !placesBefore.at(i).isEmpty())
                ts3::log(QString::fromLatin1("[test] shutdown: reader's place %1 -> %2").arg(placesBefore.at(i), placeOf(tb)));
            // 2.7.1: what TS Media's pictures look like in TeamSpeak's chat now (the chat shown or hidden, light or dark).
            ts3::log(QString::fromLatin1("[test] shutdown: chat view %1 (%2, %3): %4")
                         .arg(i + 1)
                         .arg(tb->isVisible() ? QString::fromLatin1("shown") : QString::fromLatin1("hidden"))
                         .arg(chatcolors::isDark(chatcolors::fromPalette(tb->palette()).base) ? QString::fromLatin1("dark chat") : QString::fromLatin1("light chat"))
                         .arg(picturesLeft(doc)));
        }
#endif

        // Anything of ours still living inside TeamSpeak's widgets (e.g. the upload toast in a chat
        // browser) would outlive the DLL's code.
        QList<QPointer<QWidget>> leftovers;
        for (QWidget* w : QApplication::allWidgets()) {
            if (w->objectName().startsWith(QLatin1String("tsmedia")))
                leftovers.append(w);
        }
        for (const QPointer<QWidget>& w : leftovers)
            delete w.data();

#ifdef TSMEDIA_TESTHOOKS
        ts3::log(QStringLiteral("[test] shutdown: chat gone at %1 ms").arg(shutdownClock.elapsed()));
#endif
        delete g_access.data(); // 2.2 servergroup: stops its timers and a running icon upload
        delete g_peers.data(); // 2.2 protocol: the store, the presence directory, the transport
        delete g_gifs.data();  // 2.5 GIFs: before Core (it holds Core and its connections)
#ifdef TSMEDIA_TESTHOOKS
        ts3::log(QStringLiteral("[test] shutdown: peers and link-preview hub gone at %1 ms").arg(shutdownClock.elapsed()));
#endif

        delete g_core.data(); // waits for probe workers
#ifdef TSMEDIA_TESTHOOKS
        ts3::log(QStringLiteral("[test] shutdown: core gone at %1 ms").arg(shutdownClock.elapsed()));
#endif

        // 2.2 emoji: joins the renderer's worker, releases its DirectWrite / Direct2D objects and pictures.
        emoji::shutdown();

        // Every mf::VideoPlayer is gone now (viewer windows, inline players).
        if (g_mediaFoundation) {
            mf::shutdown();
            g_mediaFoundation = false;
        }

#ifdef TSMEDIA_TESTHOOKS
        ts3::log(QStringLiteral("[test] shutdown: done in %1 ms").arg(shutdownClock.elapsed()));
#endif
        // 2.2 foundation: last, so the steps above can still log.
        plog::shutdown();
    };
    if (QThread::currentThread() == qApp->thread())
        cleanup();
    else
        QMetaObject::invokeMethod(qApp, cleanup, Qt::BlockingQueuedConnection);
}

// ============================================================================================
// Optional functions
// ============================================================================================

TS3_EXPORT int ts3plugin_offersConfigure()
{
    return PLUGIN_OFFERS_CONFIGURE_QT_THREAD;
}

TS3_EXPORT void ts3plugin_configure(void* handle, void* qParentWidget)
{
    Q_UNUSED(handle);
    showSettings(static_cast<QWidget*>(qParentWidget));
}

TS3_EXPORT void ts3plugin_registerPluginID(const char* id)
{
    ts3::pluginId = str(id);
}

TS3_EXPORT const char* ts3plugin_commandKeyword()
{
    return "tsmedia";
}

TS3_EXPORT int ts3plugin_processCommand(uint64 serverConnectionHandlerID, const char* command)
{
    const QString cmd = str(command).trimmed().toLower();
    const uint64  sch = serverConnectionHandlerID;

    if (cmd == QLatin1String("send")) {
        onGuiThread([] {
            if (g_chat)
                g_chat->pickAndSendFiles();
        });
    } else if (cmd == QLatin1String("voice")) { // 2.2 voice
        onGuiThread([] { recordVoice(VoiceController::Origin::Command); });
    } else if (cmd == QLatin1String("poll")) { // 2.3 poll: the keyboard way to the New poll window
        onGuiThread([] {
            if (g_chat && g_chat->polls())
                g_chat->polls()->openCreator(nullptr); // the chat on screen; it says why where it can't
        });
    } else if (cmd == QLatin1String("music") || cmd.startsWith(QLatin1String("music "))) { // 2.3 live music
        // "music": choose a file; "music pause" / "music play" / "music stop": the playing one; "music <path>":
        // that file. (2.3 polish review: pause and play are what they say, not a toggle: "pause" on another
        // server tab played the waiting music on and took the user back to its tab.)
        const QString arg = str(command).trimmed().mid(5).trimmed();
        onGuiThread([arg] {
            if (!g_music)
                return;
            if (arg.isEmpty())
                g_music->pick(g_chat ? g_chat->mainWindow() : nullptr);
            else if (arg.compare(QLatin1String("stop"), Qt::CaseInsensitive) == 0)
                g_music->stop();
            else if (arg.compare(QLatin1String("pause"), Qt::CaseInsensitive) == 0)
                g_music->pause();
            else if (arg.compare(QLatin1String("play"), Qt::CaseInsensitive) == 0)
                g_music->play();
            else
                g_music->start(QDir::fromNativeSeparators(arg.startsWith(QLatin1Char('"')) && arg.endsWith(QLatin1Char('"')) ? arg.mid(1, arg.size() - 2) : arg));
        });
    } else if (cmd == QLatin1String("settings")) {
        onGuiThread([] { showSettings(nullptr); });
    } else if (cmd == QLatin1String("cache")) {
        onGuiThread([] {
            if (g_core)
                g_core->openCacheFolder();
        });
    } else if (cmd == QLatin1String("cancel")) {
        onGuiThread([sch] { cancelUploads(sch); });
    } else if (cmd == QLatin1String("update")) { // 2.2 updater
        onGuiThread([sch] {
            if (g_updater && upd::Updater::builtIn())
                g_updater->checkNow(upd::Updater::Origin::Chat);
            else
                ts3::printInfo(sch, i18n::t("Updates are turned off in versions you build yourself. Check "
                                            "github.com/Metihttp/Teamspeak_Media_chat/releases for new versions."));
        });
    } else if (cmd == QLatin1String("datasaver") || cmd.startsWith(QLatin1String("datasaver "))) {
        // 2.2 data saver: "/tsmedia datasaver [on|off|default]" (the argument is checked there).
        const QString arguments = cmd.mid(9).trimmed().left(40);
        onGuiThread([sch, arguments] {
            if (datasaver::runCommand(sch, arguments))
                serverSettingsChanged();
        });
    } else if (cmd == QLatin1String("proxy") || cmd.startsWith(QLatin1String("proxy "))) {
        // 2.6 chat proxy: "/tsmedia proxy [on|off]" (anything else: the usage warning).
        const QString arguments = cmd.mid(5).trimmed().left(40);
        onGuiThread([sch, arguments] { proxy::commands::runCommand(sch, arguments); });
    } else if (cmd == QLatin1String("diag") || cmd == QLatin1String("diagnostics")) { // 2.2 diagnostics
        onGuiThread([] { showDiagnostics(nullptr); });
    } else if (cmd == QLatin1String("debug")) {
        onGuiThread([sch] {
            if (!g_chat)
                return;
            const QString path = ts3::dataDir() + QStringLiteral("/widget_dump.txt");
            QFile         file(path);
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(g_chat->dumpWidgetTree().toUtf8()) >= 0)
                ts3::printInfo(sch, i18n::t("Diagnostics saved to %1. Attach this file to your bug report.").arg(QDir::toNativeSeparators(path)));
            else
                ts3::printWarning(sch, i18n::t("Couldn't save diagnostics to %1. Check that you can write to that folder.").arg(QDir::toNativeSeparators(path)));
        });
    } else {
        // A typo gets a hint instead of silently showing the list.
        if (!cmd.isEmpty() && cmd != QLatin1String("help"))
            ts3::printWarning(sch, i18n::t("Unknown command “%1”.").arg(str(command).trimmed().left(40)));
        printHelp(sch);
    }
    return 0;
}

TS3_EXPORT void ts3plugin_freeMemory(void* data)
{
    free(data);
}

TS3_EXPORT int ts3plugin_requestAutoload()
{
    return 1;
}

TS3_EXPORT void ts3plugin_initMenus(struct PluginMenuItem*** menuItems, char** menuIcon)
{
    struct Item {
        MenuId         id;
        QString        text;
        PluginMenuType type = PLUGIN_MENU_TYPE_GLOBAL;
    };
    const Item items[] = {
        {MenuSend, i18n::t("Send files to chat…")},
        {MenuVoice, i18n::t("Record voice message…")}, // 2.2 voice: next to the other way of sending
        // 2.2 data saver: an enable/disable pair (the SDK can't change a menu item's text or check mark).
        {MenuPauseDownloads, i18n::t("Pause automatic downloads on this server")},
        {MenuResumeDownloads, i18n::t("Resume automatic downloads on this server")},
        // 2.6 chat proxy: an enable/disable pair too (design 1.4): exactly one of them is enabled.
        {MenuProxyOn, proxy::texts::menuOnText()},
        {MenuProxyOff, proxy::texts::menuOffText()},
        // 2.7 dark mode: an enable/disable pair too: exactly one of them is enabled.
        {MenuDarkOn, i18n::t("Turn on dark mode")},
        {MenuDarkOff, i18n::t("Turn off dark mode")},
        {MenuSettings, i18n::t("Settings…")},
        {MenuCache, i18n::t("Open media cache folder")},
        {MenuUpdate, i18n::t("Check for updates…")}, // 2.2 updater (official builds only)
        {MenuGiveAccess, i18n::t("Give TS Media chat access"), PLUGIN_MENU_TYPE_CLIENT},     // 2.2 servergroup
        {MenuRemoveAccess, i18n::t("Remove TS Media chat access"), PLUGIN_MENU_TYPE_CLIENT}, // 2.2 servergroup
    };
    QVector<const Item*> shown;
    for (const Item& item : items) {
        if (item.id != MenuUpdate || upd::Updater::builtIn())
            shown.append(&item);
    }
    const int count = shown.size();

    *menuItems = static_cast<PluginMenuItem**>(malloc(sizeof(PluginMenuItem*) * (count + 1)));
    for (int i = 0; i < count; ++i) {
        auto* item = static_cast<PluginMenuItem*>(malloc(sizeof(PluginMenuItem)));
        item->type = shown.at(i)->type;
        item->id   = shown.at(i)->id;
        copyText(item->text, PLUGIN_MENU_BUFSZ, shown.at(i)->text);
        copyText(item->icon, PLUGIN_MENU_BUFSZ, QString());
        (*menuItems)[i] = item;
    }
    (*menuItems)[count] = nullptr;
    *menuIcon           = nullptr;
#ifdef TSMEDIA_TESTHOOKS
    ts3::log(QStringLiteral("[test] initMenus: %1 items").arg(count));
#endif
}

TS3_EXPORT void ts3plugin_initHotkeys(struct PluginHotkey*** hotkeys)
{
    struct Hotkey {
        const char* keyword;
        QString     description;
    };
    const Hotkey keys[] = {
        {"tsmedia_send", i18n::t("Send files to the current chat")},
        {"tsmedia_cancel", i18n::t("Cancel all uploads")},
        {"tsmedia_reply", i18n::t("Reply to the last message in the current chat")}, // 2.2 reply
        {proxy::commands::kHotkey, proxy::texts::hotkeyDescription()},               // 2.6 chat proxy: never opens a window
        {"tsmedia_darkmode", i18n::t("Turn dark mode on or off")},                   // 2.7 dark mode
    };
    constexpr size_t count = sizeof(keys) / sizeof(keys[0]);

    *hotkeys = static_cast<PluginHotkey**>(malloc(sizeof(PluginHotkey*) * (count + 1)));
    for (size_t i = 0; i < count; ++i) {
        auto* hk = static_cast<PluginHotkey*>(malloc(sizeof(PluginHotkey)));
        copyText(hk->keyword, PLUGIN_HOTKEY_BUFSZ, QString::fromLatin1(keys[i].keyword));
        copyText(hk->description, PLUGIN_HOTKEY_BUFSZ, keys[i].description);
        (*hotkeys)[i] = hk;
    }
    (*hotkeys)[count] = nullptr;
#ifdef TSMEDIA_TESTHOOKS
    ts3::log(QStringLiteral("[test] initHotkeys: %1 hotkeys").arg(count));
#endif
}

TS3_EXPORT void ts3plugin_onMenuItemEvent(uint64 serverConnectionHandlerID, enum PluginMenuType type, int menuItemID, uint64 selectedItemID)
{
    Q_UNUSED(type);
    if (AccessGroup::handleMenuItem(serverConnectionHandlerID, menuItemID, selectedItemID)) // 2.2 servergroup
        return;
    Q_UNUSED(selectedItemID);
    const uint64 sch = serverConnectionHandlerID; // the current server tab
    switch (menuItemID) {
    case MenuPauseDownloads: // 2.2 data saver
    case MenuResumeDownloads:
        onGuiThread([sch, pause = menuItemID == MenuPauseDownloads] {
            if (datasaver::setFromMenu(sch, pause))
                serverSettingsChanged();
            else
                updateMenus(); // e.g. a stale pair after a reload
        });
        break;
    case MenuSend:
        onGuiThread([] {
            if (g_chat)
                g_chat->pickAndSendFiles();
        });
        break;
    case MenuSettings:
        onGuiThread([] { showSettings(nullptr); });
        break;
    case MenuCache:
        onGuiThread([] {
            if (g_core)
                g_core->openCacheFolder();
        });
        break;
    case MenuUpdate: // 2.2 updater: the result shows in Settings → About & updates → Updates (or the update dialog)
        onGuiThread([] {
            showSettings(nullptr);
            if (g_settings) // the dialog opens on the page used last; the result is on this one
                g_settings->showTab(SettingsDialog::Tab::About);
            if (g_updater)
                g_updater->checkNow(upd::Updater::Origin::Settings);
        });
        break;
    case MenuVoice: // 2.2 voice
        onGuiThread([] { recordVoice(VoiceController::Origin::Menu); });
        break;
    case MenuProxyOn: // 2.6 chat proxy: the line says what happened (nothing saved: the window opens)
    case MenuProxyOff:
        onGuiThread([sch, menuItemID] { proxy::commands::handleMenu(menuItemID, sch); });
        break;
    case MenuDarkOn: // 2.7 dark mode
    case MenuDarkOff:
        onGuiThread([on = menuItemID == MenuDarkOn] { setDarkMode(on); });
        break;
    default:
        break;
    }
}

TS3_EXPORT void ts3plugin_onHotkeyEvent(const char* keyword)
{
    const QString key = str(keyword);
    if (key == QLatin1String("tsmedia_send")) {
        onGuiThread([] {
            if (g_chat)
                g_chat->pickAndSendFiles();
        });
    } else if (key == QLatin1String("tsmedia_cancel")) {
        onGuiThread([] { cancelUploads(0); });
    } else if (key == QLatin1String("tsmedia_reply")) { // 2.2 reply
        onGuiThread([] {
            if (g_chat)
                g_chat->replyToLatest();
        });
    } else if (key == QLatin1String(proxy::commands::kHotkey)) { // 2.6 chat proxy: on if off, else off (a line, never a window)
        onGuiThread([key] { proxy::commands::handleHotkey(key, ts3::currentConnection()); });
    } else if (key == QLatin1String("tsmedia_darkmode")) { // 2.7 dark mode: on if off, else off
        onGuiThread([] { setDarkMode(!Settings::instance().darkMode); });
    }
}

// ============================================================================================
// Client events
// ============================================================================================

TS3_EXPORT void ts3plugin_onConnectStatusChangeEvent(uint64 serverConnectionHandlerID, int newStatus, unsigned int errorNumber)
{
    Q_UNUSED(errorNumber);
    const uint64 sch = serverConnectionHandlerID;
#ifdef TSMEDIA_TESTHOOKS
    // Test builds only: selftest_options.txt "quiet" mutes TeamSpeak's notification sounds and the
    // microphone of localhost connections for this session (live tests run unattended).
    if (newStatus == STATUS_CONNECTION_ESTABLISHED || newStatus == STATUS_CONNECTED) {
        onGuiThread([sch] { quietLocalConnection(sch); });
    }
    // Test builds only, and only against localhost servers (checked when the hooks fire).
    if (newStatus == STATUS_CONNECTION_ESTABLISHED) {
        onGuiThread([sch] {
            singleShotOwned(3000, g_core.data(), [sch] {
                selfTestUpload(sch);
                selfTestVoice(sch); // 2.2 voice
            });
            singleShotOwned(6000, g_core.data(), [sch] {
                if (!takeTrigger(QStringLiteral("selftest_play.txt"), nullptr))
                    return;
                if (!isLocalServer(sch)) {
                    ts3::log(QStringLiteral("[test] self-test play skipped: not a localhost server"));
                    return;
                }
                selfTestPlay(sch, 0);
            });
        });
    }
#endif
    PeerHub::onConnectStatus(sch, newStatus); // 2.2 protocol: HELLO once connected, forget on disconnect
    onGuiThread([] { updateMenus(); });
    AccessGroup::handleConnectStatus(sch, newStatus); // 2.2 servergroup
    if (newStatus == STATUS_CONNECTION_ESTABLISHED || newStatus == STATUS_DISCONNECTED) {
        // 2.2 per-server settings: the server's stored name, the data saver notice, Settings → Servers.
        onGuiThread([sch, newStatus] {
            if (newStatus == STATUS_CONNECTION_ESTABLISHED)
                datasaver::onConnectionEstablished(sch);
            // 2.3.2: the server's version and platform into the log, once per connection.
            if (newStatus == STATUS_CONNECTION_ESTABLISHED && g_core)
                g_core->noteServer(sch);
            if (g_settings)
                g_settings->reloadServers();
        });
    }
    if (newStatus != STATUS_DISCONNECTED)
        return;
    onGuiThread([sch] {
        if (g_core)
            g_core->onConnectionLost(sch);
        if (g_music) // 2.3 live music: it stops (the bar says why)
            g_music->connectionLost(sch);
    });
}

TS3_EXPORT void ts3plugin_currentServerConnectionChanged(uint64 serverConnectionHandlerID)
{
    onGuiThread([] { updateMenus(); }); // another server tab: its connection state counts now
    AccessGroup::handleCurrentConnectionChanged(serverConnectionHandlerID); // 2.2 servergroup
    // 2.3: every server tab shares TeamSpeak's one chat input, so nothing of it hides: the hold-to-record
    // strip (a hold ends, kept in the window) and the music bar belong to their own tab.
    const uint64 sch = serverConnectionHandlerID;
    onGuiThread([sch] {
        if (g_chat) // 2.5 GIFs: a picker with the GIFs tab closes (a click would go to another server's chat)
            g_chat->closeGifPicker();
        if (g_chat && g_chat->voice())
            g_chat->voice()->serverTabChanged(sch);
        if (g_music)
            g_music->serverTabChanged(sch);
    });
}

// 2.3 live music: TeamSpeak's audio threads (never the GUI thread). Nothing happens unless music plays on
// that connection; the engine mixes without allocating and is detached before it is deleted.
TS3_EXPORT void ts3plugin_onEditCapturedVoiceDataEvent(uint64 serverConnectionHandlerID, short* samples, int sampleCount, int channels, int* edited)
{
#ifdef TSMEDIA_TESTHOOKS
    selfTestCapturePre(serverConnectionHandlerID, samples, sampleCount, channels, edited);
#endif
    music::onCaptured(serverConnectionHandlerID, samples, sampleCount, channels, edited);
#ifdef TSMEDIA_TESTHOOKS
    selfTestCapturePost(serverConnectionHandlerID, samples, sampleCount, channels, edited);
#endif
}

#ifdef TSMEDIA_TESTHOOKS
// Test builds only (live pass B): the voice each client sends us and its talk status, counted for the driver.
TS3_EXPORT void ts3plugin_onEditPlaybackVoiceDataEvent(uint64 serverConnectionHandlerID, anyID clientID, short* samples, int sampleCount, int channels)
{
    selfTestPlaybackVoice(serverConnectionHandlerID, clientID, samples, sampleCount, channels);
}

TS3_EXPORT void ts3plugin_onTalkStatusChangeEvent(uint64 serverConnectionHandlerID, int status, int isReceivedWhisper, anyID clientID)
{
    Q_UNUSED(isReceivedWhisper);
    selfTestTalkStatus(serverConnectionHandlerID, status, clientID);
}
#endif

TS3_EXPORT void ts3plugin_onEditMixedPlaybackVoiceDataEvent(uint64 serverConnectionHandlerID, short* samples, int sampleCount, int channels, const unsigned int* channelSpeakerArray,
                                                            unsigned int* channelFillMask)
{
    music::onPlayback(serverConnectionHandlerID, samples, sampleCount, channels, channelSpeakerArray, channelFillMask);
}

TS3_EXPORT int ts3plugin_onTextMessageEvent(uint64 serverConnectionHandlerID, anyID targetMode, anyID toID, anyID fromID, const char* fromName, const char* fromUniqueIdentifier, const char* message, int ffIgnored)
{
    Q_UNUSED(fromName);
    if (ffIgnored)
        return 0;
    const QString text = str(message);
#ifdef TSMEDIA_TESTHOOKS
    // 2.4 live pass A: what TeamSpeak hands over for messages with web links (our own come back here too), and
    // the hash the sender's pipeline computes from it (receivers compute theirs from the chat document). 2.7.5 live: also
    // for a bare web address (what is sent stays as typed).
    if (text.contains(QLatin1String("http"), Qt::CaseInsensitive) || text.contains(QLatin1String("www."), Qt::CaseInsensitive) || autolink::mayHold(text)) {
        const uint64  tSch  = serverConnectionHandlerID;
        const QString tUid  = str(fromUniqueIdentifier);
        const int     tMode = targetMode;
        onGuiThread([tSch, tMode, toID, fromID, tUid, text] {
            ts3::log(QString::fromLatin1("[test] textmsg: mode %1 to %2 from %3 (own id %4, own uid %5) sender hash %6 bbcode \"%7\"")
                         .arg(tMode)
                         .arg(toID)
                         .arg(fromID)
                         .arg(fromID == ts3::ownClientId(tSch) ? 1 : 0)
                         .arg(tUid == ts3::ownUid(tSch) ? 1 : 0)
                         .arg(linkpreview::message::identityHash(tUid, text), text.left(600)));
        });
    }
#endif
    // 2.4 link previews: our own messages with web links (the sender makes their previews; linkpreview/lphub.h
    // checks on the GUI thread that the message is ours and in a channel or private chat).
    if ((text.contains(QLatin1String("http"), Qt::CaseInsensitive) || text.contains(QLatin1String("www."), Qt::CaseInsensitive))
        && !text.contains(QLatin1String("ts3file"), Qt::CaseInsensitive)) {
        const uint64  lpSch = serverConnectionHandlerID;
        const QString lpUid = str(fromUniqueIdentifier);
        const int     mode  = targetMode;
        onGuiThread([lpSch, mode, toID, fromID, lpUid, text] {
            if (linkpreview::Hub* hub = linkpreview::Hub::instance())
                hub->onTextMessage(lpSch, mode, toID, fromID, lpUid, text);
            if (g_gifs) // 2.5 GIFs: our own GIF links, in every chat (the server chat too)
                g_gifs->onTextMessage(lpSch, mode, toID, fromID, lpUid, text);
        });
    }
    if (!text.contains(QLatin1String("ts3file"), Qt::CaseInsensitive))
        return 0;
    const uint64  sch         = serverConnectionHandlerID;
    const QString sender      = str(fromUniqueIdentifier); // 2.2 album: filled in by the server, so it can be trusted
    const bool    privateChat = targetMode == TextMessageTarget_CLIENT;
    onGuiThread([sch, text, sender, privateChat, toID, fromID] {
        if (g_core)
            g_core->onTextMessage(sch, text, sender);
        // 2.2 protocol: media of a private chat, so only that partner's private reactions count (S0: our
        // own private messages come here too, from our own id to the partner's).
        if (privateChat && g_peers) {
            const QString partner = fromID == ts3::ownClientId(sch) ? ts3::clientUid(sch, toID) : sender;
            QStringList   keys;
            for (const MediaLink& link : MediaLink::findInMessage(text))
                keys.append(link.key());
            g_peers->notePrivateMedia(sch, partner, keys);
        }
    });
    return 0; // never hide the message: the link is the fallback for clients without the plugin
}

TS3_EXPORT int ts3plugin_onServerErrorEvent(uint64 serverConnectionHandlerID, const char* errorMessage, unsigned int error, const char* returnCode, const char* extraMessage)
{
    // 2.2 servergroup: answers to Server access requests (TeamSpeak's own print is suppressed only for them)
    if (AccessGroup::handleServerError(serverConnectionHandlerID, errorMessage, error, returnCode, 0, false))
        return 1;
    // 2.2 protocol: answers to plugin commands (the extra message has the flood "retry in N ms").
    if (PeerHub::onServerError(serverConnectionHandlerID, error, returnCode, extraMessage, false))
        return 1;
    const QString rc = str(returnCode);
    if (rc.isEmpty() || !g_core || !g_core->isOwnReturnCode(rc))
        return 0;
    const uint64  sch   = serverConnectionHandlerID;
    const QString msg   = str(errorMessage);
    const QString extra = str(extraMessage).left(200); // 0x020c: "retry in <n>ms" (FloodGovernor)
    onGuiThread([sch, error, rc, msg, extra] {
        if (g_core)
            g_core->onServerError(sch, error, rc, msg, false, extra);
    });
    return 1; // handled: the plugin shows its own, friendlier message
}

TS3_EXPORT int ts3plugin_onServerPermissionErrorEvent(uint64 serverConnectionHandlerID, const char* errorMessage, unsigned int error, const char* returnCode, unsigned int failedPermissionID)
{
    // 2.2 servergroup: Server access requests; the failed permission marks what needs a higher admin
    if (AccessGroup::handleServerError(serverConnectionHandlerID, errorMessage, error, returnCode, failedPermissionID, true))
        return 1;
    if (PeerHub::onServerError(serverConnectionHandlerID, error, returnCode, nullptr, true)) // 2.2 protocol
        return 1;
    const QString rc = str(returnCode);
    if (rc.isEmpty() || !g_core || !g_core->isOwnReturnCode(rc))
        return 0;
    const uint64  sch = serverConnectionHandlerID;
    const QString msg = str(errorMessage);
    onGuiThread([sch, error, rc, msg] {
        if (g_core)
            g_core->onServerError(sch, error, rc, msg, true);
    });
    return 1;
}

TS3_EXPORT void ts3plugin_onFileTransferStatusEvent(anyID transferID, unsigned int status, const char* statusMessage, uint64 remotefileSize, uint64 serverConnectionHandlerID)
{
    Q_UNUSED(remotefileSize);
    AccessGroup::handleTransferStatus(transferID, status, statusMessage, serverConnectionHandlerID); // 2.2 servergroup: its icon upload
    const QString msg = str(statusMessage);
    const uint64  sch = serverConnectionHandlerID;
    onGuiThread([transferID, status, msg, sch] {
        if (g_core)
            g_core->onTransferStatus(transferID, status, msg, sch);
    });
}

// The answer to requestFileInfo (no return code: the file's name says which question it answers). Two
// features ask: Server access checks its group icon, and 2.3.2 Core waits for the server to have all of
// an uploaded file before its message goes (and asks about a download that came out short).
TS3_EXPORT void ts3plugin_onFileInfoEvent(uint64 serverConnectionHandlerID, uint64 channelID, const char* name, uint64 size, uint64 datetime)
{
    Q_UNUSED(datetime);
    AccessGroup::handleFileInfo(serverConnectionHandlerID, channelID, name, size); // 2.2 servergroup
    if (!g_core || !g_core->wantsFileInfo())
        return; // not Core's: TeamSpeak's own file browser, or the icon check
    const uint64  sch     = serverConnectionHandlerID;
    const QString file    = str(name);
    const quint64 bytes   = static_cast<quint64>(size);
    const uint64  channel = channelID;
    onGuiThread([sch, channel, file, bytes] {
        if (g_core)
            g_core->onFileInfo(sch, channel, file, bytes);
    });
}

// ============================================================================================
// 2.2 protocol: plugin commands and channel membership (presence, reactions)
// ============================================================================================

TS3_EXPORT void ts3plugin_onPluginCommandEvent(uint64 serverConnectionHandlerID, const char* pluginName, const char* pluginCommand, anyID invokerClientID,
                                               const char* invokerName, const char* invokerUniqueIdentity)
{
    // Checked (ours, size, magic) before anything is copied; the invoker fields come from the server.
    PeerHub::onPluginCommand(serverConnectionHandlerID, pluginName, pluginCommand, invokerClientID, invokerName, invokerUniqueIdentity);
}

// 2.3 live music: the own client left the music's channel (moved, kicked, banned, timed out): it stops.
// Only while music plays (an atomic read: TeamSpeak's thread); a move missed meanwhile is caught by the
// controller's check every second.
static void musicClientMoved(uint64 sch, anyID client, uint64 newChannel)
{
    if (!music::active())
        return; // nothing playing: no GUI-thread call for every move on the server
    onGuiThread([sch, client, newChannel] {
        if (g_music)
            g_music->clientMoved(sch, client, newChannel);
    });
}

TS3_EXPORT void ts3plugin_onClientMoveEvent(uint64 serverConnectionHandlerID, anyID clientID, uint64 oldChannelID, uint64 newChannelID, int visibility, const char* moveMessage)
{
    Q_UNUSED(moveMessage);
    PeerHub::onClientMove(serverConnectionHandlerID, clientID, oldChannelID, newChannelID, visibility);
    musicClientMoved(serverConnectionHandlerID, clientID, newChannelID); // 2.3 live music
}

TS3_EXPORT void ts3plugin_onClientMoveTimeoutEvent(uint64 serverConnectionHandlerID, anyID clientID, uint64 oldChannelID, uint64 newChannelID, int visibility, const char* timeoutMessage)
{
    Q_UNUSED(timeoutMessage);
    PeerHub::onClientMove(serverConnectionHandlerID, clientID, oldChannelID, newChannelID, visibility);
    musicClientMoved(serverConnectionHandlerID, clientID, newChannelID); // 2.3 live music
}

TS3_EXPORT void ts3plugin_onClientMoveMovedEvent(uint64 serverConnectionHandlerID, anyID clientID, uint64 oldChannelID, uint64 newChannelID, int visibility, anyID moverID,
                                                 const char* moverName, const char* moverUniqueIdentifier, const char* moveMessage)
{
    Q_UNUSED(moverID);
    Q_UNUSED(moverName);
    Q_UNUSED(moverUniqueIdentifier);
    Q_UNUSED(moveMessage);
    PeerHub::onClientMove(serverConnectionHandlerID, clientID, oldChannelID, newChannelID, visibility);
    musicClientMoved(serverConnectionHandlerID, clientID, newChannelID); // 2.3 live music
}

TS3_EXPORT void ts3plugin_onClientKickFromChannelEvent(uint64 serverConnectionHandlerID, anyID clientID, uint64 oldChannelID, uint64 newChannelID, int visibility, anyID kickerID,
                                                       const char* kickerName, const char* kickerUniqueIdentifier, const char* kickMessage)
{
    Q_UNUSED(kickerID);
    Q_UNUSED(kickerName);
    Q_UNUSED(kickerUniqueIdentifier);
    Q_UNUSED(kickMessage);
    PeerHub::onClientMove(serverConnectionHandlerID, clientID, oldChannelID, newChannelID, visibility);
    musicClientMoved(serverConnectionHandlerID, clientID, newChannelID); // 2.3 live music
}

TS3_EXPORT void ts3plugin_onClientKickFromServerEvent(uint64 serverConnectionHandlerID, anyID clientID, uint64 oldChannelID, uint64 newChannelID, int visibility, anyID kickerID,
                                                      const char* kickerName, const char* kickerUniqueIdentifier, const char* kickMessage)
{
    Q_UNUSED(kickerID);
    Q_UNUSED(kickerName);
    Q_UNUSED(kickerUniqueIdentifier);
    Q_UNUSED(kickMessage);
    PeerHub::onClientMove(serverConnectionHandlerID, clientID, oldChannelID, newChannelID, visibility);
    musicClientMoved(serverConnectionHandlerID, clientID, newChannelID); // 2.3 live music
}

TS3_EXPORT void ts3plugin_onClientBanFromServerEvent(uint64 serverConnectionHandlerID, anyID clientID, uint64 oldChannelID, uint64 newChannelID, int visibility, anyID kickerID,
                                                     const char* kickerName, const char* kickerUniqueIdentifier, uint64 time, const char* kickMessage)
{
    Q_UNUSED(kickerID);
    Q_UNUSED(kickerName);
    Q_UNUSED(kickerUniqueIdentifier);
    Q_UNUSED(time);
    Q_UNUSED(kickMessage);
    PeerHub::onClientMove(serverConnectionHandlerID, clientID, oldChannelID, newChannelID, visibility);
    musicClientMoved(serverConnectionHandlerID, clientID, newChannelID); // 2.3 live music
}

// Chat redesign (P2): TeamSpeak downloaded a client's avatar: Cozy heads draw it.
TS3_EXPORT void ts3plugin_onAvatarUpdated(uint64 serverConnectionHandlerID, anyID clientID, const char* avatarPath)
{
    // TeamSpeak's callbacks may come from its own thread: the chat is only touched on the GUI thread.
    // 2.3 chat-visuals: TeamSpeak's file is remembered for the client (empty: the avatar went).
    const uint64  sch  = serverConnectionHandlerID;
    const QString path = avatarPath ? QString::fromUtf8(avatarPath).left(1024) : QString();
    onGuiThread([sch, clientID, path] {
        if (g_chat && g_chat->layout())
            g_chat->layout()->avatarUpdated(sch, clientID, path);
    });
}

TS3_EXPORT void ts3plugin_onClientDisplayNameChanged(uint64 serverConnectionHandlerID, anyID clientID, const char* displayName, const char* uniqueClientIdentifier)
{
    Q_UNUSED(uniqueClientIdentifier);
    PeerHub::onClientRenamed(serverConnectionHandlerID, clientID, displayName);
}
