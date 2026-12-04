<div align="center">

# TS Media chat

**Discord-style images, GIFs, videos, voice messages, polls, live music, link previews, replies and HD emoji in the TeamSpeak 3 chat**

[![Download TS Media chat](https://img.shields.io/github/v/release/Metihttp/Teamspeak_Media_chat?style=for-the-badge&label=Download&color=5865F2)](https://github.com/Metihttp/Teamspeak_Media_chat/releases/latest)

For TeamSpeak 3.6.x on Windows 10 and 11 · Free to use · Not for TeamSpeak 5 or 6

No cloud · No telemetry · Files stay on your TeamSpeak server

[![Latest release](https://img.shields.io/github/v/release/Metihttp/Teamspeak_Media_chat?label=latest%20release&color=2e7d32)](https://github.com/Metihttp/Teamspeak_Media_chat/releases/latest)
[![TeamSpeak 3.6.x](https://img.shields.io/badge/TeamSpeak-3.6.x-1d6aa5)](#install)
[![Windows 10 and 11](https://img.shields.io/badge/Windows-10%20%7C%2011-005a9e)](#install)
[![License: proprietary](https://img.shields.io/badge/license-proprietary-555555)](#license-and-credits)

[Install](#install) · [User guide](docs/USAGE.md) · [Server admins](#server-admin-guide) · [FAQ](docs/FAQ.md) · [Changelog](CHANGELOG.md)

</div>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/hero-dark.png">
  <img src="docs/images/hero-light.png" width="100%" alt="TeamSpeak 3 chat with TS Media chat in the Cozy layout with message bubbles, avatars, names and times above the messages: a photo album shown as a grid under its caption with reactions, an inline video player, a voice message, and a reply with an emoji and a reaction">
</picture>

**TS Media chat** is a plugin for the TeamSpeak 3 client on Windows. Drop a file on the chat, paste a screenshot or record a voice message, and everyone with the plugin sees it right in the chat.

## Why TS Media chat

- **Send anything.** Drag & drop, paste with Ctrl+V or use the paperclip in the chat input, with a caption, spoilers or as an album.
- **Hold to talk.** Hold the microphone in the chat input to record a voice message; let go to send it.
- **Anonymous polls.** Ask the channel, vote on the card, see the results; nobody sees who voted for what.
- **Live music.** Play a song to your channel through your own voice and keep talking over it.
- **See and play it inline.** Photos, GIFs, album grids, videos, audio and voice messages, right in the chat.
- **Link previews.** YouTube links show their title, channel and thumbnail and play in a small player window over TeamSpeak; links to pictures, GIFs and videos, and to GIF and media sites like Tenor, Giphy, Imgur or Klipy (clips, stickers, memes), show and play inline; well-known sites (Vimeo, Spotify, X, GitHub, Wikipedia, …) and other web pages get a card like Discord's. Previews of links other people with the plugin send come from your TeamSpeak server, so your PC never contacts that website. Other links load from their website by themselves; you can switch that to click-to-load, or to your TeamSpeak friends only.
- **Chat proxy (new in 2.6).** Link previews, the YouTube player and update checks can go through an HTTP or SOCKS5 proxy, such as your VPN app's local port, while TeamSpeak itself stays direct. Turn it on and off from the Plugins menu, a hotkey or the settings ([below](#chat-proxy)).
- **A modern chat.** Names, avatars and times above grouped messages, Telegram-like bubbles with yours on the right, and centred system lines, only in your own view. Your chat zoom is remembered, and TS Media's own lines stay readable on any theme.
- **Dark mode (new in 2.7).** One switch turns all of TeamSpeak into a calm, warm dark theme — the channel tree, the chat, menus and dialogs — and back to your own TeamSpeak style exactly ([below](#dark-mode)).
- **Format your text (new in 2.7).** Select text in the chat input and right-click for bold, italic, underline or a spoiler; people with TS Media see spoilers as bars until they click them ([below](#format-your-text)).
- **Web addresses are links (new in 2.7.5).** `example.com` or `discord.gg/abc` written without `https://` shows as a link and opens with one click, like TeamSpeak's own links; nothing is loaded for it ([which addresses](docs/USAGE.md#web-addresses-as-links)).
- **Reply and react.** Reply to any message, Discord-style, and react to any message or media with any emoji.
- **HD emoji.** Sharp Windows 11 emoji in the chat, TeamSpeak's own emoji button opening an HD picker, and big emoji for messages of only emoji.
- **Your GIFs, one click away.** The picker's GIFs tab keeps the GIFs you send (Giphy, Tenor, Klipy, Imgur and other GIF sites, GIF links and GIF files you upload), like Telegram; *Save to GIFs* keeps any other. Stored only on your PC.
- **Browse every item.** A gallery viewer with zoom, a full video player and keyboard shortcuts.
- **Works for everyone.** People without the plugin get a normal TeamSpeak download link.
- **Stays on your server.** Files go to the channel's file browser, never to a cloud service.
- **Keeps itself up to date.** If you agree, updates from GitHub install with one click, every file checked against its SHA-256. Important fixes signed by the author install by themselves and start with your next TeamSpeak start.

## Install

1. Download **`TSMedia-<version>.ts3_plugin`** from the [latest release](https://github.com/Metihttp/Teamspeak_Media_chat/releases/latest).
2. Close TeamSpeak, then double-click the file. TeamSpeak's own installer opens and shows the author **MehdiHttp**: that is this project (GitHub [@Metihttp](https://github.com/Metihttp)). Click **Install**, and answer **Yes** when it asks whether to activate the add-on.
3. Start TeamSpeak again and type `/tsmedia` in the chat. The plugin replies with its version and commands.

If nothing happens, enable the plugin in **Tools → Options → Addons**.

**Requirements:** TeamSpeak 3 Client 3.6.x on Windows 10 or 11; TeamSpeak 5 and 6 are not supported. The package contains a 64-bit and a 32-bit DLL; the 32-bit one is untested. Your server group needs file transfer permissions ([server admin guide](#server-admin-guide)). H.264 videos (most .mp4 files) play out of the box; other formats may need a video extension from the Microsoft Store ([FAQ](docs/FAQ.md#a-video-doesnt-play)).

<details>
<summary><b>Updates, uninstall and portable installs</b></summary>

- **Updates:** from 2.2.0 on, the plugin asks once whether to check GitHub for updates, then asks before installing each one; from 2.4.0 on, important fixes signed by the author install without asking and start with the next TeamSpeak start ([how updates work](docs/UPDATES.md)). From 2.1 or older, install the latest version by hand once: close TeamSpeak, double-click the new `.ts3_plugin`. Settings and the cache are kept.
- **Uninstall:** use **Tools → Options → Addons**, or close TeamSpeak and delete `tsmedia_win64.dll` and `tsmedia_win32.dll` from `%APPDATA%\TS3Client\plugins`; delete the `tsmedia` folder there to remove the settings, cache and log too. Sent files stay on the servers.
- **Portable TeamSpeak:** uses the `config` folder inside the TeamSpeak folder instead of `%APPDATA%\TS3Client`.

</details>

## How it works

```mermaid
flowchart LR
    send["You drop or paste a file"] --> server["Channel file browser<br>on your TeamSpeak server"]
    server --> with["Plugin users<br>see it inline"]
    server --> without["Everyone else<br>gets a download link"]
```

The file is uploaded with TeamSpeak's own file transfer into the channel you are in, and an ordinary TeamSpeak file link is posted. People with the plugin see the media in its place. People without it see the link and a short grey note, *TS Media chat plugin required to view this in chat*, that links to this page.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/with-without-dark.png">
  <img src="docs/images/with-without-light.png" width="100%" alt="The same chat messages twice. Without the plugin: a file link followed by a grey note saying the TS Media chat plugin is required. With TS Media chat: the Cozy layout with names, avatars and message bubbles, and the photo shown inline in the chat.">
</picture>

## Send files

Drop files on the chat, press <kbd>Ctrl</kbd>+<kbd>V</kbd> in the chat input, click the **paperclip** at its left end (**Photo or video** or **Document**), or use **Plugins → TS Media chat → Send files to chat…** (also `/tsmedia send` and a hotkey). The send window opens; nothing is sent until you click **Send**. Hold <kbd>Ctrl</kbd> while dropping to send right away, or <kbd>Shift</kbd> for TeamSpeak's own drop.

<p align="center">
  <img src="docs/images/compose.png" width="560" alt="The Send to chat window for the channel Lobby with three photos as large tiles, one covered as a spoiler, the line 3 of 5 people here will see it in the chat with a Who? button, Send as an album switched on, a caption field, and the Add files…, Send 3 images and Cancel buttons">
</p>

- **Caption** (up to 300 characters), **Mark as spoiler** per item, and **Send as an album** for 2 to 10 pictures and videos.
- **Edit…** crops a picture, draws on it and pixelates or blacks out details. Edited copies are sent without photo metadata; unedited photos are sent as they are.
- **Quality:** videos over 25 MB become a 720p MP4 on your computer before the upload. *Original* sends the file as it is.
- **Who will see it:** *3 of 5 people here will see it in the chat. The others get a download link.*

The file is stored in the channel you are in; the message goes to the chat tab you are looking at. More in the [user guide](docs/USAGE.md#sending-files).

## View media

- **Photos and GIFs** up to 15 MB load automatically; larger ones when you click them.
- **Albums** show as one grid. **Spoilers** stay blurred until clicked.
- **Videos and audio files** play inline. Other files appear as cards that open in their default app.
- **Reactions with any emoji:** click the round button on a picture, or right-click → **Add reaction**; **+** opens the emoji picker. Text messages, links, replies and polls get them too (point at the message → **Add reaction**, or right-click → **Add reaction…**).
- **Checked downloads:** a file that differs from the one that was sent is blocked (*File doesn't match what was sent*).
- **Link previews:** YouTube cards, pictures, GIFs and videos under their web links (also from GIF and media sites), and cards for well-known sites and other web pages ([below](#link-previews)).
- **Sharp at any size:** previews follow the chat's text, so they grow with Windows display scaling (200% on a 4K screen), with Ctrl + mouse wheel over the chat and with TeamSpeak's chat font. **Preview size** (Small, Normal, Large, Larger) makes them smaller or larger than the text.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/album-dark.png">
  <img src="docs/images/album-light.png" width="100%" alt="An album of five photos in the TeamSpeak chat under the sender's caption, one of them covered as a spoiler, with a row of reactions below it; next to it an MP3 playing inline with its own reactions, a PDF file card, a reply to the album and two more messages">
</picture>

Clicking a photo opens the **gallery viewer**. Right-click a preview for Save as…, Copy file and more, or drag it out into a folder ([right-click menu and shortcuts](docs/USAGE.md#right-click-menu)).

## Link previews

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/link-previews-dark.png">
  <img src="docs/images/link-previews-light.png" width="100%" alt="Link previews in the TeamSpeak chat in the Cozy layout with bubbles. Left: Alice's link to a Tenor page with the GIF itself playing under it, a sun setting over a neon grid, with reactions; Bob's link to a news page on www.example.com with a web card: the site name Example News, the title A calm day at the lake draws thousands of visitors, a short text, a thumbnail and the page's green bar. Right: Carol's Vimeo link with a site card: Vimeo, the author Quiet Places, the title Northern lights over the lake, in real time, a short text and the video's picture with a play button and 4:05; below it your own GitHub link on the right with a GitHub card for example/lake-timelapse with its description and a thumbnail">
</picture>

- **YouTube** links get a card with the title, channel and thumbnail. Play shows the video with YouTube's own player in a small window of its own over TeamSpeak (privacy-enhanced mode, nothing loaded before you press Play; 64-bit TeamSpeak only, the 32-bit one opens your browser; turn it off to always open your browser); the title and the channel name open the video in your browser.
- **Links to pictures, GIFs and videos** show the file right in the chat, like one sent with TS Media: the gallery viewer, animated GIFs, inline video.
- **GIF and media sites** (Tenor, Giphy, Imgur, Klipy, Reddit, Streamable, Imgflip, Pinterest, 9GAG and more): the GIF or video itself, GIF-like videos playing silently in a loop. Klipy's clips, stickers and memes work. Klipy's GIF pages (`klipy.com/gifs/…`) are behind Klipy's own bot check for apps that don't run a browser; TS Media then asks Klipy's public oEmbed for the GIF, whose answer doesn't name it yet, so they get no preview for now and start working by themselves once Klipy fixes that answer.
- **Cards** for well-known sites (Vimeo, SoundCloud, Spotify, Apple Music, Dailymotion, X, Bluesky, Twitch, Kick, Steam, GitHub, Wikipedia, Telegram, Discord invites, Reddit) and for other web pages: site, title, a short text and a picture; a click opens the link in your browser. Turn the other web pages off on their own with **Show cards for other web pages**.
- **Nextcloud and ownCloud** share links show the picture, GIF or video itself; other files and folders get a small card with the name, type and size. Only servers on the public internet: links to a server on a LAN, a VPN or a private address are never loaded.
- **Made by the sender:** when someone with TS Media sends such a link in a channel or private chat, their plugin loads it once and puts the preview in the channel's files. You see it from your TeamSpeak server and never contact that website.
- **Your own links** show their preview at once from your own download (*Making the preview…* until then).
- **Other links** (from people without the plugin) load their preview from the website by themselves when they show on your screen, which shows that website your IP address: cards always, pictures, GIFs and videos within your automatic download limit (15 MB by default; videos use your video limit if you set one). Larger files get a **Load preview** card with their size. Cards for other web pages show nothing while they load or when they fail: right-click the message → **Load link previews** loads (or retries) them by hand. Turn off **Load link previews automatically** to load them only when you click (**Load preview**, or **Load link previews** in a message's menu).
- On by default: turn them off in **Settings → Link previews**, or right-click one → **Hide preview**. Previews use your Windows proxy if you have one, or the [chat proxy](#chat-proxy) ([more about link previews](docs/USAGE.md#link-previews)).

## Chat proxy

Where YouTube, Klipy and other sites are filtered, a VPN app's TUN or VPN mode sends TeamSpeak's own traffic abroad too, and TeamSpeak servers in your country often can't be reached that way. The chat proxy (new in 2.6) does it the other way round: only TS Media's own web traffic goes through your VPN app's local proxy port, and TeamSpeak stays direct.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/chat-proxy-dark.png">
    <img src="docs/images/chat-proxy-light.png" width="441" alt="The Chat proxy window: Use a chat proxy for link previews, the YouTube player and update checks is on, with the type SOCKS5, the server 127.0.0.1, the port 2080 and an empty optional user name and password, a hint with the usual ports of VPN apps, the buttons Find my VPN app, Paste from clipboard and Test with the result Works · 612 ms, When the chat proxy is off: Use Windows proxy settings or No proxy (direct), and the status In use: SOCKS5 proxy 127.0.0.1:2080 · working">
  </picture>
</p>

- **What uses it:** link previews (YouTube, Klipy and other GIF and media sites, cards for sites and pages, Nextcloud shares), the YouTube player and update checks. **Never** TeamSpeak's server connection, voice, chat or file transfers. Previews you send are still shared through your TeamSpeak server, so friends without a VPN see them too.
- **Set it up:** the first time, **Plugins → TS Media chat → Turn on chat proxy** opens the *Chat proxy* window. **Find my VPN app** finds v2rayN, Throne, Nekoray, Clash Verge Rev or Hiddify at their usual ports on this PC; or choose SOCKS5 or HTTP, `127.0.0.1` and your app's port. Press **Test**, then **OK**. A login is optional; its password is stored with Windows DPAPI.
- **Easy on and off:** **Turn on chat proxy** / **Turn off chat proxy** in the Plugins menu, a TeamSpeak hotkey (*Turn the chat proxy on or off*), `/tsmedia proxy on` / `off`, or the button in **Settings → Privacy → Chat proxy**. Nothing is retyped, and it applies at once.
- **Fails closed:** when the proxy doesn't work, TS Media never goes direct instead. Automatic previews wait (*Paused · the proxy isn't working*), and one line in the chat says why, with **Turn off chat proxy**.
- While it is off (the default), TS Media uses your Windows proxy settings as before, or no proxy if you choose.

[How to use it with your VPN app](docs/FAQ.md#how-do-i-use-ts-media-with-my-vpn-app) · [all of its settings](docs/SETTINGS.md#chat-proxy) · [privacy](docs/PRIVACY-SECURITY.md#chat-proxy)

## Voice messages

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/voice-dark.png">
  <img src="docs/images/voice-light.png" width="100%" alt="Left, under Hold the microphone, let go to send: a voice message card in the chat with a play button, its waveform, its length and reactions, and below it the microphone in the chat input held to record, red, with the strip above the input showing a red dot, 0:04 of 5:00, a live waveform and Release to send · Move away to cancel. Right, under Plugins menu or /tsmedia voice: the Voice message window while recording, with a red dot, a live waveform, 0:07 of 5:00, and Cancel and Send buttons">
</picture>

Press and hold the **microphone** at the right end of the chat input: recording starts at once, and a strip above the input shows the time and a live waveform. Let go and it is sent. To cancel, move the pointer away from the microphone before you let go (or press <kbd>Esc</kbd>). With the keyboard, **Plugins → TS Media chat → Record voice message…** or `/tsmedia voice` opens a small window with **Send** and **Cancel**. Up to 5 minutes; your TeamSpeak microphone is muted while you record, so voice activation doesn't send you live. [More about voice messages](docs/USAGE.md#voice-messages).

## Polls and live music

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/polls-music-dark.png">
  <img src="docs/images/polls-music-light.png" width="100%" alt="Left, under Anonymous polls: a poll in the chat after voting, Which map tonight?, with Harbor 25 percent, Desert Town 63 percent ticked as your choice and Night Market 12 percent, 8 votes, Retract vote and reactions under the card. Right, under The paperclip in the chat input: the paperclip menu open above the chat input with Photo or video, Document, Poll and Live music; under Live music: the music bar above the chat input with Morning Walk, pause, 1:23 of 3:45, a position slider, the volume and Stop">
</picture>

- **Polls:** paperclip → **Poll**, type a question and 2 to 10 answers. Everyone with the plugin votes on the poll card and sees the percentages, the counts and the total once they voted; people without it read the poll as text. Votes are anonymous ballots: nobody, not even the poll's author, can see who voted for what ([how polls work](docs/POLLS.md)).
- **Live music:** paperclip → **Live music** (or `/tsmedia music`), then pick a file. It plays to your channel through your own voice, so everyone hears it, with or without the plugin, and you can keep talking. A slim bar above the chat input pauses, seeks, sets the volume and stops; on another server tab it stays, compact, and the music pauses until you come back. Channels set to Opus Music sound best ([more about live music](docs/USAGE.md#live-music)).

## Chat layout

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/chat-layout-dark.png">
  <img src="docs/images/chat-layout-light.png" width="100%" alt="The same chat in the two layouts of TS Media chat. Cozy with bubbles, the default: a day divider reading Today, October 10, 2026, join lines centred on small pills with an icon and their time, avatars with names and times above messages in rounded bubbles, your own message on the right in a tinted bubble with its time and without a name or avatar, reactions under a text message, a message that mentions you highlighted, a run of join events folded into +3 more events, and the message under the pointer with its time and the Add reaction, Reply, Copy text and More buttons. Compact: the same messages one line each with the time in front">
</picture>

TeamSpeak's chat gets a modern look in your own view: names, avatars and times above the messages, messages of one person grouped, each message in its own bubble like Telegram (yours on the right, tinted, with their time), day dividers, and join or leave lines as small centred rows with an icon (runs of them fold into *+N more events*). Point at a message for **Add reaction**, **Reply**, **Copy text** and **More**; messages that mention you are highlighted. Choose *Cozy* (the default), *Compact* (one line per message) or *TeamSpeak classic* in **Settings → Chat → Chat layout**. Nobody else sees a difference.

## Dark mode

<p align="center">
  <img src="docs/images/dark-mode.png" width="100%" alt="TeamSpeak 3 in TS Media chat's dark mode: the menu bar, tool bar and server tabs, the channel tree with Bob selected, the info panel and the chat in a warm charcoal theme with cream text and a terracotta accent; in the chat, messages from Alice and your own in the Cozy layout with bubbles, a photo of a mountain lake, a Wikipedia link card, and the chat input at the bottom">
</p>

New in 2.7: one switch turns all of TeamSpeak into a warm, modern dark theme: the main window with its menus and tool bar, the channel tree, the chat and the info panel, tool tips, scroll bars, TeamSpeak's dialogs (Options, Connect, Bookmarks, Identities, Permissions, …), the title bars and every TS Media window. It acts at once, with no restart, and only on your PC.

- **Turn it on or off** in **Settings → Chat → Appearance → Dark mode**, with **Plugins → TS Media chat → Turn on dark mode** / **Turn off dark mode**, or with a hotkey (*Turn dark mode on or off* in **Tools → Options → Hotkeys**). TS Media remembers it, so TeamSpeak starts dark.
- **Your own style is kept.** Dark mode doesn't change **Tools → Options → Design**: turn it off and the style you use there (light, the community dark skin or your own) is back exactly, the lines in your chats get their colors and text style back (lines that came in while it was on get your style's; kinds of lines dark mode shows alike get one color your style gives their group) and pictures and cards follow at once, also when you turn TS Media off while dark mode is on ([details](docs/FAQ.md#dark-mode-and-my-own-teamspeak-skin)).
- **Old lines read well.** Lines already in the chat get dark-friendly colors, also someone's black `[COLOR]` text. Nothing changes outside TeamSpeak.

[More about dark mode](docs/USAGE.md#dark-mode) · [dark mode and your own skin](docs/FAQ.md#dark-mode-and-my-own-teamspeak-skin)

## Replies and emoji

- **Reply:** right-click a message → **Reply**, or press <kbd>Alt</kbd>+<kbd>↑</kbd> in the chat input (again for older messages). A bar above the input shows what you are replying to; <kbd>Enter</kbd> sends, <kbd>Esc</kbd> cancels.
- With the plugin, a reply shows a small reply line above it; click it to jump to the original. Right-click the original → **View 2 replies** lists the answers.
- Without the plugin (or on 2.1), people see an italic quote line, *↪ Alice · 21∶14: “the start of her message…”*, followed by the reply.
- **HD emoji:** emoji and TeamSpeak's smileys in messages show as sharp, colorful pictures, and emoji in reply lines too; a message of only emoji shows them large. Open the picker with TeamSpeak's own emoticon button or <kbd>Ctrl</kbd>+<kbd>E</kbd>.
- **GIFs tab:** the picker's **GIFs** page shows the GIFs you sent, newest first; a click sends one again (a GIF file is uploaded again). Right-click a GIF in the chat → **Save to GIFs** to keep it; nothing is sent anywhere and opening the tab contacts no website ([GIFs](docs/USAGE.md#gifs)).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/replies-emoji-dark.png">
  <img src="docs/images/replies-emoji-light.png" width="100%" alt="A TeamSpeak chat in the Cozy layout with HD emoji in the messages, two replies with a reply row above each, a message of three large laughing emoji, the Replying to Alice bar above the chat input with the microphone at the input's right end, and the emoji picker open above TeamSpeak's own emoji button next to the input, with a search for heart">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/gifs-dark.png">
  <img src="docs/images/gifs-light.png" width="100%" alt="The emoji picker opened from TeamSpeak's emoji button on its GIFs tab: a grid of twelve GIF thumbnails, newest first, with the pointer on party.gif and the footer reading party.gif, Uploads the file again, 1.8 MB. On the left the chat: Carol, Bob and Alice talk about last night's sky, and your own message on the right, a Tenor link sent again from the tab, shows its GIF of northern lights playing, with a reaction under it">
</picture>

More in the user guide: [replies](docs/USAGE.md#replies) and [emoji](docs/USAGE.md#emoji).

## Format your text

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/formatting-dark.png">
  <img src="docs/images/formatting-light.png" width="100%" alt="Left, under Select text, then right-click: the chat input with the words the last episode selected and its right-click menu open above it, with Bold, Italic, Underline and Spoiler and their keys Alt+Shift+B, I, U and S right after Select All. Right, under People with TS Media see spoilers as bars: a chat in the Cozy layout with bold, italic and underlined words, a message whose spoiler shows as grey bars, one word per bar, and a message whose spoiler was clicked and shows its text">
</picture>

New in 2.7: select text in the chat input and right-click it for **Bold**, **Italic**, **Underline** or **Spoiler** (<kbd>Alt</kbd>+<kbd>Shift</kbd>+<kbd>S</kbd> is Spoiler from the keyboard).

- Bold, italic and underline are TeamSpeak's own formatting, so everyone sees them, also without the plugin.
- People with TS Media 2.7 see a text spoiler as bars until they click it, and a link inside it gets no preview until then. Everyone else reads `[spoiler]the text[/spoiler]`: a spoiler is no secret ([what it hides and doesn't](docs/PRIVACY-SECURITY.md#text-spoilers)).

[More about formatting your text](docs/USAGE.md#formatting-your-text)

## Settings

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/settings-dark.png">
    <img src="docs/images/settings-light.png" width="640" alt="The TS Media chat settings: a sidebar with the pages Chat, Emoji and GIFs, Sending, Receiving and playback, Link previews, Privacy, Servers, and About and updates, showing the Chat page with the Appearance card and its Dark mode switch, the Chat layout tiles Cozy, Compact and TeamSpeak classic, and the Messages switches">
  </picture>
</p>

Open them with **Plugins → TS Media chat → Settings…** or `/tsmedia settings`. New in 2.7: pages in a sidebar, cards and switches, sharp and roomy at any display scaling, and a question before unsaved changes are dropped. Most changed:

- **Chat layout:** *Cozy*, *Compact* or *TeamSpeak classic*.
- **Chat text size:** the Ctrl + mouse wheel zoom of every chat, shown in percent and remembered when TeamSpeak restarts (Chat page).
- **Only from friends:** links from people without TS Media load their preview by themselves only when you marked the sender as a Friend in TeamSpeak (Link previews page).
- **Download images, GIFs and voice messages automatically up to** (15 MB). Videos and audio download when played.
- **Data saver:** pause automatic downloads everywhere, or on one server.
- **When you drop files on the chat:** *Open the send window* or *Send right away*.
- **Compress videos larger than** (on, 25 MB).

All options: [settings reference](docs/SETTINGS.md).

## Server admin guide

The plugin uses TeamSpeak's own file transfer. **If a user can upload and download files in a channel with the file browser, the plugin works for them.** Nothing has to be installed on the server, only permissions.

**One-click group:** as a server admin, open **Settings → Servers → Server access** and click **Create TS Media chat group**. It creates a `tsmediachat` server group with an icon and the file permissions. Then right-click a user → **TS Media chat → Give TS Media chat access**.

**By hand**, grant these in **Permissions → Server Groups → File Transfer**:

| Permission | Needed for | Rule |
| --- | --- | --- |
| `i_ft_file_upload_power` | sending (uploading) | at least the channel's `i_ft_needed_file_upload_power` |
| `i_ft_file_download_power` | seeing media inline, downloading | at least the channel's `i_ft_needed_file_download_power` |
| `i_ft_directory_create_power` | creating `/tsmedia` and `/tsmedia/previews` | at least the channel's `i_ft_needed_directory_create_power`; without it, files go to the channel root |

> [!WARNING]
> On a default TeamSpeak server, the **Guest** server group cannot upload. New users can't send anything until they get the `tsmediachat` group or `i_ft_file_upload_power`.

Password-protected channels are not supported, and clients must reach the file transfer port (TCP 30033 by default). The [full server admin guide](docs/SERVER-ADMIN.md) covers the group's permissions, ServerQuery, quotas and housekeeping.

## Privacy & security

- **Your files stay on your TeamSpeak server.** No cloud, no telemetry.
- **Web requests: the update check, link previews and the YouTube player.** The update check goes to GitHub, automatically only after you turn it on. **Link previews** (on by default, switches in **Settings → Link previews**): when you send a YouTube link or a link to a picture, GIF or video (and since 2.5 any web page) in a channel or private chat, your PC loads it once from that website and puts the preview in the channel's files; people with TS Media then see it from your TeamSpeak server and never contact the website. With **Load link previews automatically** on (the default), a link from someone without the plugin is loaded from its website by your PC, which sees your IP address; turn it off to load such links only when you click **Load preview**, or turn on **Only from friends** to load only the links of people you marked as Friend in TeamSpeak by themselves; links from people you blocked in TeamSpeak never load by themselves. Previews go through your Windows proxy if one is set, or through the chat proxy when you turn it on. Web pages are read only up to the end of their head (a Kick clip's page: its first 512 KB; a Nextcloud or ownCloud share page: until the part that says what the share is, at most 512 KB) and never shown or run. [Details](docs/PRIVACY-SECURITY.md#link-previews).
- **The YouTube player connects only after you press Play.** Then your PC connects to YouTube and Google (and WebView2 to Microsoft), as in a browser; it plays in a private profile, and *Play YouTube videos in a TS Media window* off opens videos in your browser instead. [Details](docs/PRIVACY-SECURITY.md#playing-youtube-videos).
- **The chat proxy is off by default.** When you turn it on, link previews, the YouTube player and update checks go through the proxy you chose (normally your VPN app on 127.0.0.1). That proxy sees which websites are contacted, but not the pages (unless you installed its own certificate). TeamSpeak's own connections never use it, and when it fails nothing goes direct instead. Its password is stored with Windows DPAPI for your Windows account. [Details](docs/PRIVACY-SECURITY.md#chat-proxy).
- **Your channel sees that you have TS Media** (and its version), and your reactions. Both go through TeamSpeak only and can be turned off in **Settings → Privacy**.
- **A reply quotes the original:** its author's name and the start of the message, readable by everyone in that chat.
- **The microphone is only on** while you hold the microphone button, or while the *Voice message* window shows *Recording*.
- **Channel members can open what you send.** Files stay until someone deletes them.
- **Received programs are never run**, only shown in Explorer.
- **Chat links are treated as untrusted.** Sizes, previews, names and checksums are checked.

The DLL is not code-signed; every update file is checked against the SHA-256 listed in the GitHub release. All details: [privacy & security](docs/PRIVACY-SECURITY.md).

## Troubleshooting

<details>
<summary><b>TeamSpeak shows "Bad Image" with error status <code>0xc0000020</code></b></summary>

Windows considers the plugin DLL damaged, usually by an antivirus product or an incomplete download. Close TeamSpeak and reinstall a fresh download. If it happens again, add an antivirus exclusion for `%APPDATA%\TS3Client\plugins`.

</details>

<details>
<summary><b>Dropping files opens a window instead of sending</b></summary>

That is the send window, new in 2.2. Hold <kbd>Ctrl</kbd> while dropping to send right away, or choose *Send right away* in **Settings → Sending → When you drop files on the chat**.

</details>

<details>
<summary><b>Link previews or YouTube don't load where websites are filtered</b></summary>

Use the [chat proxy](#chat-proxy) with your VPN app's local port, and keep the app's TUN or VPN mode off so that TeamSpeak stays direct: [how to set it up](docs/FAQ.md#how-do-i-use-ts-media-with-my-vpn-app).

</details>

<details>
<summary><b>A video doesn't play</b></summary>

H.264 (most .mp4 files) works out of the box. HEVC, VP9 and AV1 need the matching extension from the Microsoft Store, and Windows N editions need the Media Feature Pack. [Details in the FAQ](docs/FAQ.md#a-video-doesnt-play).

</details>

More answers in the [FAQ](docs/FAQ.md).

## Build from source

You need Visual Studio 2022 Build Tools, Qt 5.15.2, Git and Python 3; one script builds the package. Copies you build yourself never update themselves. See [building from source](docs/BUILDING.md) and the [architecture overview](docs/ARCHITECTURE.md).

## Support and feedback

Found a bug? Check the [FAQ](docs/FAQ.md), then [open a bug report](https://github.com/Metihttp/Teamspeak_Media_chat/issues/new?template=bug_report.yml). Type `/tsmedia diag` in the chat and press *Copy* to get the versions, settings and recent plugin messages for its *Diagnostic info* box (file names are left out unless you include them).

Ideas, suggestions or questions? Message me on Telegram: [@metii](https://t.me/metii).

## License and credits

Copyright (c) 2026 MehdiHttp. All rights reserved.

This project is **not open source** and comes with no open-source license. The source code is published for transparency and reference. You are welcome to install and use the official releases, but copying, modifying or redistributing the code or the built files requires the author's permission (apart from what GitHub's Terms of Service allow, such as viewing and forking on GitHub).

- Author: **MehdiHttp** (GitHub [@Metihttp](https://github.com/Metihttp), Telegram [@metii](https://t.me/metii))
- [BlurHash](https://github.com/woltapp/blurhash) by Wolt (MIT License), ported in `src/blurhash.cpp`.
- [TeamSpeak 3 Client Plugin SDK](https://github.com/teamspeak/ts3client-pluginsdk), copyright TeamSpeak Systems GmbH, included as a git submodule and not covered by this project's copyright.
- Qt 5.15 (The Qt Company), loaded from the TeamSpeak installation at runtime; Windows Media Foundation (Microsoft) for video, audio and voice messages.
- Microsoft Edge WebView2 SDK loader (Microsoft, BSD-style license, reproduced in [THIRD-PARTY-NOTICES](docs/THIRD-PARTY-NOTICES.md)), linked into the YouTube player helper; the WebView2 Runtime is part of Windows.
- The names of the top-level domains that web addresses are recognized by (`src/autolinktlds.inc`, 2.7.5) come from the [Public Suffix List](https://publicsuffix.org) (Mozilla Public License 2.0, see [THIRD-PARTY-NOTICES](docs/THIRD-PARTY-NOTICES.md)).
- TeamSpeak is a trademark of TeamSpeak Systems GmbH; Discord is a trademark of Discord Inc. This project is not affiliated with or endorsed by either of them.
