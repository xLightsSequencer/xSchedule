xSchedule is a show player/scheduler designed to control
USB/DMX/sACN(e1.31)/ArtNET(e.1.17)/DDP controllers.


Latest releases are found at https://github.com/xLightsSequencer/xSchedule
Videos tutorials are found at videos.xlights.org
Issue Tracker is found here: https://github.com/xLightsSequencer/xSchedule/issues

XSCHEDULE RELEASE NOTES
---------------------------------
2027.01  ??? ??, 2027
    -enh (derwin)              Main window: a strip under the toolbar shows the playing step with its progress and time,
                               why it plays, and what comes next (issue #41)
    -enh (derwin)              Main window: brightness and volume are normal buttons, playlist lengths are shown as
                               m:ss, and the status line fits on one row (issue #41)
    -enh (ryanbuzzanca)        Main window: the lists, their buttons and the month of the calendar no longer shrink
                               away in a small window, and it opens a bit larger the first time. Your buttons use the
                               whole width and scroll when there are many. Text on coloured rows can be read in dark
                               mode, and the lights button says automatic, on or off (issue #257)
    -enh (derwin)              Main window: the controller list and warnings use colours that suit dark mode (issue #106)
    -enh (ryanbuzzanca)        Options, Schedule Playlist, Event and the playlist editor fit small and scaled screens:
                               they scroll, OK and Cancel stay in view, Esc and the close box cancel, and the title
                               says which playlist you edit (issue #257)
    -enh (derwin)              Web interface: a Buttons page with your buttons, next to the controller status (issue #40)
    -enh (derwin)              Web interface: Home shows the elapsed and remaining time, and has labelled Shuffle, Loop
                               playlist and Loop step buttons. On a phone the player comes first (issue #40)
    -enh (derwin)              Web interface: a dark theme, used when your browser or phone is set to dark (issue #40)
    -enh (derwin)              Web interface: on a phone, tabs at the bottom switch between the pages (issue #40)
    -bug (ryanbuzzanca)        Web interface: long names wrap instead of running over the buttons, a long list of
                               playlists scrolls and can be searched, the list on Home follows the playing song
                               beyond the tenth, a light Nav Color gets dark text, and the menu, the settings and the
                               zoom of the browser work with the keyboard and on a phone (issue #257)
    -bug (ryanbuzzanca)        Web interface: the eye button goes back to automatic, so lights switched on and off
                               again while nothing plays no longer keep the next show dark. Every page says when the
                               lights are switched off by hand. The same goes for the command Toggle output to lights
                               (issue #259)
    -bug (ryanbuzzanca)        Web interface: the pages, the guest buttons too, say when there is no connection to
                               xSchedule, and a command that arrives late no longer stops a later show (issue #260)
    -bug (ryanbuzzanca)        Web interface: the Test page shows which models are on and can switch all of them off,
                               and Home says when a test color lies over the show (issue #265)
    -bug (ryanbuzzanca)        Web interface: "Settings Saved" only appears when they were saved, and Reset to default
                               asks first (issue #269)
    -bug (ryanbuzzanca)        Web interface: volume and brightness are sliders on every device, Home follows a changed
                               schedule, Playlists marks what plays, late answers no longer replace newer ones, and a
                               quick login is not refused (issue #279)
    -enh (dkulp)               Date and time fields follow Windows dark mode (issue #42)
    -enh (ryanbuzzanca)        Small windows (output processing, matrices, buttons, OSC, MIDI timecode, IP lists and
                               more): OK and Cancel at the bottom right, Esc and the close box cancel, columns fit
                               their text, and buttons stay visible in a small window (issue #257)
    -enh (ryanbuzzanca)        Remote Falcon and SMS windows: OK and Cancel at the bottom right, Esc and the close box
                               cancel, SMS Options fits on a small screen and scrolls, and the coloured messages can
                               be read in dark mode (issue #257)
    -bug (derwin)              Web interface: the playing step is highlighted as soon as Home opens (issue #40)
    -bug (ryanbuzzanca)        Calendar: the first schedule of a show can be edited from a night's window (issue #257)
    -bug (ryanbuzzanca)        Playlist and song names with a comma work in Remote Falcon requests, events, Run Command
                               items, and buttons and commands that take one name (issue #125)
    -bug (ryanbuzzanca)        Run command at end of current step keeps a comma written as \, and no longer drops
                               commands whose parameters contain a | (issue #126)
    -bug (ryanbuzzanca)        Refresh current playlist no longer crashes xSchedule while a schedule is active but
                               nothing is playing (issue #123)
    -bug (ryanbuzzanca)        Set current text: movement= changes the movement instead of the orientation, which made
                               the text disappear (issue #129)
    -bug (ryanbuzzanca)        The time left shows 0, not a huge number, when a step runs past its length (issue #131)
    -bug (ryanbuzzanca)        An abandoned game closes after 15 seconds also while a web page is open (issue #132)
    -bug (ryanbuzzanca)        SMS plugin: allowing a message no longer holds up the lights while the reply is sent.
                               Replies go out in the background, one after another (issue #187)
    -bug (ryanbuzzanca)        SMS plugin: Maximum Messages Per Phone Number is saved, and a limit of 1 lets through 1
                               message, not 2. Ok in Options doesn't count messages again (issue #188)
    -bug (ryanbuzzanca)        SMS plugin: Ok in Options no longer doubles the magic words or keeps deleted ones, and
                               options that can't be saved are used all the same, with a message (issue #189)
    -bug (ryanbuzzanca)        SMS plugin: a crash or a full disk while Options is saved no longer costs you the
                               logins and the other options
    -bug (ryanbuzzanca)        SMS plugin: messages older than an hour count as old as they are, instead of twice that,
                               so they stay up to Maximum Message Age (issue #190)
    -bug (ryanbuzzanca)        The SMS web page shows all messages when about 25 or more are waiting (issue #191)
    -bug (ryanbuzzanca)        SMS plugin: a comma in the Default Message, and accents there and in the parameters of
                               magic words, work. Message length counts most emoji as one character (issue #193)
    -bug (ryanbuzzanca)        SMS plugin: a new Message Retrieve Interval is used as soon as you press Ok (issue #194)
    -bug (ryanbuzzanca)        SMS plugin: Ok in Options no longer answers visitors a second time, and messages you
                               allowed stay allowed (issue #217)
    -bug (ryanbuzzanca)        SMS plugin: after a restart messages are not answered or played a second time, and two
                               visitors can send the same text at once. Magic words and Display in upper case work with
                               accented letters, and a message that can't be read no longer holds up the others (issue
                               #276)
    -bug (ryanbuzzanca)        SMS plugin: changes to the blacklist, whitelist and phone blacklist files are used at
                               once. Messages wait while the profanity service gives no answer instead of being
                               refused, and "&" and "<" are shown as sent (issue #277)
    -bug (israrali-dev/derwin) Plugin playlist item: the Event Parm is saved with the show, and its box can be
                               filled in as soon as Event is picked as the Action
    -bug (ryanbuzzanca)        The song queue no longer stays paused after Stop all now, Clear playlist queue or Next
                               step, so the next requested song plays (issue #134)
    -bug (ryanbuzzanca)        A requested song plays when a schedule with a priority above 10 has finished but is
                               still in its time window, instead of black lights (issue #143)
    -bug (ryanbuzzanca)        A gracefully interrupting schedule with a priority above 10 plays at once over a
                               requested song, instead of black lights (issue #143)
    -bug (ryanbuzzanca)        A gracefully interrupting schedule no longer waits forever for a playlist that is paused
                               (issue #143)
    -bug (ryanbuzzanca)        Play specified playlist next: starts also with a paused schedule behind the song, and in
                               the middle of a step if something else takes the place of the playlist it waits for
    -bug (ryanbuzzanca)        A playlist started by hand carries on after Play specified playlist now then resume, also
                               when Play specified playlist next was waiting for it
    -bug (ryanbuzzanca)        Jump to specified step and Restart step in current playlist also end a pause for the
                               lights (issue #134)
    -bug (ryanbuzzanca)        Setting Force Local IP back to blank in Options no longer crashes xSchedule or turns off
                               output to lights (issue #144)
    -bug (ryanbuzzanca)        The lights no longer blink black when a schedule ends, or a playlist stops at the end of
                               its step, while something is playing (issue #154)
    -bug (ryanbuzzanca)        A playlist started by hand carries on when a schedule of the same playlist reaches its
                               hard stop (issue #154)
    -bug (ryanbuzzanca)        Stopping a playlist started by hand always stops the schedule playing the same playlist
                               too (issue #170)
    -bug (ryanbuzzanca)        SMS plugin: with moderation on, the Success Response is sent when you allow the
                               message, not already when it arrives (issue #207)
    -bug (ryanbuzzanca)        SMS plugin: the word lists find a word next to "!", a comma or an emoji. Blacklist.txt
                               as it comes holds "ho" and "God", so "Thank God!" is now refused too (issue #209)
    -bug (ryanbuzzanca)        SMS plugin: a space at the end of a line in the word lists no longer hides that entry,
                               and a new line at the end of Blacklist.txt no longer refuses "hello. world"
    -bug (ryanbuzzanca)        SMS plugin: entries with a space, a hyphen or an accent in the word lists now work.
                               "hard on" is in Blacklist.txt, so "you worked hard on this" is refused (issue #221)
    -bug (ryanbuzzanca)        SMS plugin: a comma between two words is shown as a space, and a message that is cut
                               to a word in the blacklist is refused (issue #221)
    -bug (derwin)              A shuffled playlist with too few songs to shuffle (3 or fewer) now stops at its
                               end and keeps to its loop count, instead of playing forever (issue #88)
    -bug (ryanbuzzanca)        A web server port that is in use no longer holds up the show with a message box. The
                               main window shows it, and the port is tried again every few seconds (issue #124)
    -bug (ryanbuzzanca)        Web requests to a plugin are answered once, not twice (issue #128)
    -bug (ryanbuzzanca)        A mistake in a command changes nothing and is answered with what is wrong: an unknown
                               mode in Set mode or Start test mode, a model, plugin or command that doesn't exist, or a
                               lone - or + as a number. Fire plugin event takes the plugin's name from the menu and
                               keeps text after a second | (issue #270)
    -bug (derwin)              Restart step in current playlist, and a jump to the step that plays, run all items of the
                               step again, such as Run Command, Run Process, CURL and MQTT, not only the song (issue #270)
    -bug (ryanbuzzanca)        Linux: a Run Process item with wait no longer waits forever, or crashes xSchedule when
                               the playlist is stopped, now and then when its program ends at once or doesn't
                               exist (issue #306)
    -bug (ryanbuzzanca)        Web server: the connection closes after the answer when a program asks for that,
                               backslashes in stored data and settings are kept, and a line break in a name no longer
                               makes an answer unreadable (issue #280)
    -bug (ryanbuzzanca)        A new web password logs out the pages that used the old one (issue #130)
    -bug (derwin)              Web API stash: stored text with accented or other non-ASCII characters is no
                               longer cut short (issue #96)
    -bug (ryanbuzzanca)        Ping events set to one controller fire when that controller stops answering, and
                               not for another whose address begins the same (issue #175)
    -bug (ryanbuzzanca)        ARTNet Trigger events fire: the OEM, key and sub key were misread. Check events you
                               had set to other values to make them work (issue #176)
    -bug (ryanbuzzanca)        LOR input events come back by themselves after the USB adapter was unplugged or reset
                               (issue #182)
    -bug (derwin)              Art-Net events match the right universe: universes above 255 and senders that
                               set the physical port now work, and universe 0 can be chosen (issue #100)
    -bug (ryanbuzzanca)        Serial events using the OpenDMX protocol no longer fire on the wrong channel. The sender
                               must send 512 channels and pause between frames, or the events don't fire (issue #181)
    -bug (ryanbuzzanca)        MQTT events work again by themselves after the broker was restarted (issue #177)
    -bug (ryanbuzzanca)        MQTT events notice within a minute that the broker or the network has gone, and
                               reconnect when it is back (issue #178)
    -bug (ryanbuzzanca)        MQTT events connect with a long password, such as an access token (issue #179)
    -bug (ryanbuzzanca)        MQTT events with a + or # in the topic fire, and a user name without a password is
                               sent to the broker (issue #275)
    -bug (ryanbuzzanca)        E1.31 events only look at light levels: priorities for every address and preview
                               data no longer fire them (issue #275)
    -bug (ryanbuzzanca)        Changed settings of events and remotes work at once instead of after a restart: MQTT
                               login, OSC port, SMPTE frame rate and input, MIDI timecode device, and Local IP
                               (issue #274)
    -bug (ryanbuzzanca)        Linux: serial events work again within half a minute after a USB adapter that was
                               unplugged is back (issue #274)
    -bug (derwin)              Serial events using the DMX protocol now fire; the packets were misread and
                               dropped (issue #101)
    -bug (ryanbuzzanca)        Crash reports: passwords in the show file and the log are replaced by *** (issue #226)
    -bug (ryanbuzzanca)        URL items: the log no longer shows logins, what comes after the ? in the address, or the
                               whole answer. If you shared an older log, change that password or key (issue #281)
    -bug (ryanbuzzanca)        Main window: Delete, Ctrl+C and Ctrl+V only work on a playlist or schedule while the
                               tree is in use, not while you are in another list. The question before deleting says
                               what goes, and No is the default (issue #257)
    -bug (ryanbuzzanca)        Deleting an IP to monitor is saved, and it is no longer pinged (issue #257)
    -bug (ryanbuzzanca)        A playlist or schedule that is deleted while it plays stops, instead of playing on until
                               its off time or forever. The question before deleting says so (issue #264)
    -bug (ryanbuzzanca)        Stop event playlist and Stop all event playlists turn their lights off, also when
                               nothing else plays
    -bug (ryanbuzzanca)        Reset Window Locations puts the main window and its lists back at once (issue #257)
    -bug (ryanbuzzanca)        Main window: the playback buttons are greyed out when they do nothing, such as Stop
                               during a queued song (issue #257)
    -bug (ryanbuzzanca)        A & in the name of a button shows (issue #257)
    -bug (ryanbuzzanca)        Options: a button with & < or " in it can be exported and imported again, and Cancel
                               also undoes a new default video window location (issue #282)
    -bug (derwin)              Typing in the playlist filter box no longer runs button hotkeys or asks to delete the
                               selected playlist, and Ctrl+C/Ctrl+V copy the text (issue #104)
    -bug (derwin)              Button hotkeys: letters work without Shift on Linux, Ctrl/Alt combinations no longer
                               fire them, and they act on the selected schedule's playlist like the button (issue #105)
    -bug (ryanbuzzanca)        FPP remotes no longer play another song when the master plays a sequence that none of
                               their playlists has (issue #137)
    -bug (ryanbuzzanca)        FPP remotes ignore a stop for a song that is not playing, instead of showing that song
                               for a moment or stopping the next one (issue #153)
    -bug (ryanbuzzanca)        FPP remotes no longer stop the next song as it starts, which left the lights off for up
                               to 0.2 seconds when the master went from one song to the next (issue #206)
    -bug (ryanbuzzanca)        FPP remotes stop when a schedule with a hard stop ends in the middle of a song
                               (issue #261)
    -bug (ryanbuzzanca)        Remotes stop when their master is switched off or closed in the middle of a song
                               (issue #263)
    -bug (ryanbuzzanca)        Remotes stop while their master is paused, and start again where it carries on
                               (issue #263)
    -bug (ryanbuzzanca)        FPP remotes are at the right place in the song when their copy of the sequence has
                               another frame rate than the master's (issue #271)
    -bug (ryanbuzzanca)        FPP CSV remotes play sequences with a comma in the name (issue #271)
    -bug (ryanbuzzanca)        OSC remotes follow the time or frame number an xSchedule master sends, at any frame
                               rate, instead of jumping to the start or stopping (issue #138)
    -bug (ryanbuzzanca)        OSC remotes no longer go back to the start of a song again and again when the name of
                               its step has a / in it (issue #211)
    -bug (ryanbuzzanca)        OSC remotes follow a master that sends Progress (issue #172)
    -bug (ryanbuzzanca)        OSC remotes with the /Timecode/%TIMINGITEM% path find the step by its timing item, also
                               when the step has a name of its own (issue #174)
    -bug (ryanbuzzanca)        OSC remotes stop when their master stops: an OSC master now sends -1. Remotes that get
                               seconds, frames or progress need this version as well (issue #263)
    -bug (ryanbuzzanca)        Choosing another sequence for an FSEQ step with Fast start audio updates its length
    -bug (ryanbuzzanca)        Art-Net timecode master: a looping playlist no longer tells remotes to stop each time it
                               starts again (issue #173)
    -bug (ryanbuzzanca)        MIDI timecode master: the time is no longer a minute ahead for a moment when the minute
                               changes (issue #139)
    -bug (ryanbuzzanca)        Song#:MM:SS timecode over MIDI has room for 32 steps. The Options say so, and the log
                               and Check Schedule warn about a step that has none (issue #271)
    -bug (derwin)              Timecode remotes (Art-Net, MIDI, SMPTE, OSC) stop and pause when the master does,
                               instead of jumping into the first song or starting the first playlist (issue #108)
    -bug (ryanbuzzanca)        MQTT events stay connected when an MQTT playlist item plays or another computer uses
                               the same broker: the default Client Ids now differ for every connection (issue #210)
    -bug (derwin)              Jump to specified step accepts id:<id> instead of stopping the playlist, and
                               Activate/Deactivate specified schedule accept id:<id> and any case (issue #110)
    -bug (ryanbuzzanca)        Horizontal matrices from the top with 2, 4... strands: new and From Model ones are no longer
                               mirrored, others stay as they are. If mirrored, choose the first pixel's corner (issue #219)
    -bug (derwin)              Clear playlist queue no longer stops sync remotes when the queue isn't playing (issue #111)
    -bug (ryanbuzzanca)        Remote Falcon: stopping the plugin or opening its Options no longer freezes the lights
                               or loses the request being fetched: that one plays after the next start, unless the
                               queue is cleared on start (issue #184)
    -bug (ryanbuzzanca)        Remote Falcon: plugin commands, and starting the plugin, no longer freeze the lights
                               until Remote Falcon answers. An error is shown in the plugin's window (issue #185)
    -bug (ryanbuzzanca)        Remote Falcon: if the internet isn't up when the plugin starts, the mode and viewer
                               control are asked for again until it answers, so votes are played (issue #186)
    -bug (ryanbuzzanca)        Remote Falcon: viewer_control stop holds until viewer_control start, or until the plugin
                               is started again with "Enable/Disable Remote Falcon Website" on (issue #192)
    -bug (ryanbuzzanca)        Remote Falcon: after the token is changed, the new account also gets the playlist
    -bug (ryanbuzzanca)        Remote Falcon keeps the chosen playlist when another one is deleted, the show is loaded
                               again or it is renamed. If it is gone, the window says so and no requests are fetched
                               (issue #268)
    -bug (ryanbuzzanca)        Remote Falcon and SMS plugins: after Stop or Pause they no longer start again when
                               Options is closed, the button always says what they do, and Options says why Ok is
                               grey. The link to the visitor page and long messages can be read (issue #278)
    -bug (derwin)              Remote Falcon and SMS plugins: opening Options, About, Magic Words or Insert Test
                               Messages no longer stops the show while the window is open (issue #98)
    -bug (ryanbuzzanca)        Remote Falcon and SMS plugins: turning the plugin off or closing xSchedule while the
                               plugin's Options window is open no longer crashes
    -bug (ryanbuzzanca)        Set current text: moving text starts at the right place again when the step plays again,
                               and no longer slows down the show (issue #160)
    -bug (ryanbuzzanca)        Text item: %HOUR12% and %AMPM% show 12 PM at noon and 12 AM at midnight instead of 00 AM
                               (issue #167)
    -bug (ryanbuzzanca)        Text and Screen Map items work on a matrix made from a custom model, which stayed dark
                               (issue #161)
    -bug (ryanbuzzanca)        Matrices work with a model that starts at another model (@Tree:1), or after one of most
                               kinds (>Tree:1). One whose start channel can't be worked out lights nothing, instead of
                               the props on the first channels, and Check Schedule reports it (issue #266)
    -bug (ryanbuzzanca)        A virtual matrix turned a quarter (90 CW or 90 CCW) gets a window of the right shape
                               (issue #266)
    -bug (ryanbuzzanca)        Virtual matrices no longer flicker while nothing is playing or in test mode, when output
                               processing is used (issue #163)
    -bug (ryanbuzzanca)        The lights stay on while the Virtual Matrices window is open (issue #262)
    -bug (ryanbuzzanca)        Playlist editor: Add FSEQ, Add FSEQ + Video and Add Audio Only put the songs after the
                               current step also when an item in it is selected (issue #168)
    -bug (ryanbuzzanca)        The copy of a playlist gets a name of its own, such as "Main (copy)", so buttons and
                               commands find the right one. The status bar says when it had schedules, which aren't
                               copied (issue #282)
    -bug (ryanbuzzanca)        Check Schedule no longer reports a matrix that ends exactly at the last channel as too
                               long (issue #161)
    -bug (derwin)              Text item File Read: the file is read once a second in the background instead of
                               on every frame, which could hold up the lights on a slow or network drive (issue #113)
    -bug (ryanbuzzanca)        SMS plugin: the password no longer gets into the log when something else answers in
                               place of the SMS service, such as a WiFi sign-in page (issue #224)
    -bug (derwin)              Windows: MIDI events, MIDI timecode and MIDI playlist items no longer crash
                               xSchedule when the MIDI device is opened (issue #119)
    -bug (ryanbuzzanca)        Check Schedule reports an FSEQ & Video item whose sequence is damaged or in use, instead
                               of crashing (issue #155)
    -bug (ryanbuzzanca)        Check Schedule and the log report a sequence file that is shorter than it should be,
                               such as one that was only half copied: its lights stay dark from there on (issue #272)
    -bug (ryanbuzzanca)        Settings are no longer lost when the disk is full while they are saved (issue #159)
    -bug (ryanbuzzanca)        Settings are no longer replaced by old ones when another program, such as a virus
                               scanner, has the settings file open while xSchedule starts (issue #169)
    -bug (ryanbuzzanca)        Pasting text with an invisible control character, such as a line break from Word, no
                               longer makes the saved show unreadable (issue #171)
    -bug (derwin)              A show file that can't be read is reported on the main window, and xSchedule asks
                               before saving over it, instead of quietly opening an empty show (issue #102)
    -enh (ryanbuzzanca)        Saving a large show while it plays holds up the lights for a much shorter time
                               (issue #291)
    -bug (derwin)              Calendar: a night shown step by step, and Check Season, follow Branch steps instead of
                               listing them as steps of their own (issue #95)
    -enh (ryanbuzzanca)        Text and Screen Map items and the games use less processor time on a matrix whose start
                               channel is given by controller or universe (issue #164)
    -bug (ryanbuzzanca)        Repeating schedules no longer miss a firing when the one before started some seconds
                               late, for example because its song was slow to open (issue #135)
    -bug (ryanbuzzanca)        Changing only a schedule's days of the week is saved: xSchedule asks about it on exit,
                               as for any other change (issue #136)
    -bug (ryanbuzzanca)        A schedule for the whole of every year that runs past midnight no longer stops at
                               midnight on New Year's Eve (issue #145)
    -bug (ryanbuzzanca)        Schedules that start or end on 29 February keep their off time and dates in other years,
                               where they start or end on 28 February (issue #146)
    -bug (ryanbuzzanca)        Editing or deactivating a schedule while it plays now takes effect on the running show:
                               past its new off time, or deactivated, the show ends as at its off time (issue #147)
    -bug (ryanbuzzanca)        Repeating schedules that start at sunset or another sun time keep their interval after
                               midnight instead of missing a firing (issue #148)
    -bug (ryanbuzzanca)        Schedules on from 00:00 to 00:00 also run on their end date, so a one day schedule
                               works. If you set the end date a day late to get that day, set it back (issue #149)
    -bug (ryanbuzzanca)        Web calendar and Check Season no longer leave out the last night when the clocks go
                               forward in the period shown (issue #166)
    -bug (derwin)              Schedules that fire every 90 minutes show the right next time after midnight (issue #93)
    -bug (ryanbuzzanca)        Check Season no longer stops the lights while it works, and it and a night's window no
                               longer crash when the show folder is changed while they are open (issue #165)
    -bug (ryanbuzzanca)        Change show folder command: unsaved changes are saved, with a backup, instead of a
                               question that stops the show (issue #127)
    -bug (ryanbuzzanca)        Change show folder from the web, an event or a schedule no longer crashes xSchedule when
                               a window is open on the show computer: the command fails and says so (issue #258)
    -bug (ryanbuzzanca)        Close xSchedule as a command closes without asking and saves your changes, and Change
                               show folder starts the plugins again with the new show. Closing the window yourself
                               during a show asks first, and you can cancel (issue #273)
    -bug (derwin)              The "Update Available" notice at startup no longer keeps the main window from opening
                               until somebody answers it
    -bug (ryanbuzzanca)        MIDI timecode and playlist items find their device by name. If the timecode device is
                               missing the show starts without a message box and tries it again (issue #140)
    -bug (ryanbuzzanca)        Changing the mode or closing the Events dialog no longer stops the lights for up to a
                               second when there are FPP or FPP CSV events (issue #180)
    -bug (ryanbuzzanca)        Linux: xSchedule no longer crashes when the mode or the events are changed while OSC,
                               E1.31, Art-Net or FPP packets arrive, or by FPP event items that send to all
                               FPPs (issue #285)
    -bug (ryanbuzzanca)        A serial controller on an FPP that stops answering no longer freezes the lights. It is
                               now pinged once a minute like network controllers, also for Ping events (issue #183)
    -bug (ryanbuzzanca)        Linux and macOS: xSchedule no longer crashes now and then when it closes or another show
                               folder is chosen while it pings controllers or other addresses
    -bug (derwin)              Serial playlist item: sending no longer holds up the lights while the port opens or if it
                               hangs (issue #97)
    -bug (derwin)              Song#:MM:SS timecode: a remote plays the same song as the master when the MIDI timecode
                               offset is an hour or more (issue #109)
    -bug (ryanbuzzanca)        Set step position, and remotes that join in the middle of a song, move an FSEQ step
                               forward to the right place at once, instead of one frame at a time. A separate Audio
                               item moves along (issue #141)
    -bug (ryanbuzzanca)        Audio delay: the sound starts when the delay is over also when a schedule starts the
                               playlist, after pausing or moving the position, and when the delay doesn't fall on a
                               frame. A video in a media player waits for its delay too (issue #142)
    -bug (ryanbuzzanca)        Late starting scheduled sequence uses time: a playlist that waits behind another one
                               stays silent (issue #150)
    -bug (ryanbuzzanca)        Jumping to a step of a paused playlist plays its lights as well as its sound, and a
                               paused playlist stays paused and silent after Play specified playlist now then resume.
                               A step without an FSEQ or sound that was left while paused plays normally the next time
                               (issue #151)
    -bug (ryanbuzzanca)        Every step items pause and wait together with their playlist (issue #152)
    -bug (ryanbuzzanca)        A step with a rest of step Fade gets shorter when its longest item does, and no longer
                               loads with a random length (issue #156)
    -bug (ryanbuzzanca)        An FSEQ without sound plays its last frame too
    -bug (derwin)              Set step position and the frame interval commands keep negative or too large values within
                               their limits, and buttons that press each other no longer crash xSchedule (issue #112)
    -bug (derwin)              Every nth day keeps its pattern through New Year, by counting from the year the season
                               started. Check the offset of a schedule whose dates started in an earlier year (issue #92)
    -bug (ryanbuzzanca)        A schedule with a priority above 10 finishes its step or loop at its off time before a
                               requested song plays, instead of being cut off (issue #222)
    -bug (ryanbuzzanca)        Play last step only once: a step you ask to jump to during the last step plays, instead
                               of the playlist ending (issue #249)
    -bug (ryanbuzzanca)        A playlist that loops with a Branch step ends at the schedule's off time, also with Play
                               last step only once or Stop at the end of the playlist loop. A Branch that goes back
                               counts as the end of the loop then (issue #237)
    -bug (ryanbuzzanca)        A shuffled playlist ends after its off time also when you jump to one of its steps then
    -bug (ryanbuzzanca)        Add to the current schedule n minutes during the last song: the show goes on, instead
                               of ending after that song (issue #241)
    -bug (ryanbuzzanca)        A scheduled show that was paused and still is when its next time comes starts again by
                               itself, instead of staying dark. If its last song still plays then, it starts again
                               after that song (issue #238)
    -bug (ryanbuzzanca)        A paused show whose schedule is deactivated ends, so it starts again when you activate
                               it the same evening
    -bug (derwin)              The end time shown for a schedule that runs past midnight is no longer a day late after
                               midnight (issue #91)
    -bug (ryanbuzzanca)        Many "Every year" schedules that are out of season no longer hold up the lights every
                               minute while xSchedule works out when they next start (issue #157)
    -bug (ryanbuzzanca)        With hundreds of schedules, the lights are held up for less time every minute and when a
                               playlist ends: only the rows of the playlist tree that change are updated, and when each
                               schedule runs next is worked out once (issue #293)
    -bug (derwin)              Late starting scheduled sequence uses time: repeating schedules that fire on time start
                               at the beginning, and every 90 minutes keeps to its times if xSchedule starts late (issue #90)
    -bug (ryanbuzzanca)        A queued song, or one chosen to play at the end of the current step, is loaded in the
                               background too, so the lights no longer stop for a moment when it starts (issue #158)
    -bug (ryanbuzzanca)        An event playlist step lights up and ends while no show plays, also when only "Send data
                               when not running sequence" is on. A show that ends while one plays no longer turns its
                               lights off for a moment (issue #239)
    -bug (ryanbuzzanca)        Play one random step and Jump to random step also pick at random when the playlist has
                               fewer than 4 steps, and no longer crash xSchedule when it has none (issue #242)
    -bug (ryanbuzzanca)        Run command at end of current step: when it is used several times during a step, all the
                               commands run in that order, instead of only the last one (issue #243)
    -bug (ryanbuzzanca)        Refresh current playlist: a single step still stops at its end instead of playing the
                               whole playlist, a step that loops keeps looping, and commands, songs and playlists
                               waiting for the end of the step still wait for it (issue #248)
    -bug (ryanbuzzanca)        The background playlist is still the background after it was renamed and the show is
                               opened again. Changes to it are seen when you press Ok, and deleting it ends the
                               background (issue #247)
    -bug (derwin)              Shuffle no longer leaves out a song when the first or last step plays only once and is
                               also excluded from random (issue #89)
    -bug (ryanbuzzanca)        Jumping between songs no longer fills the memory: only the song expected next is kept
                               ready, except for items with Fast start audio (issue #162)
    -bug (ryanbuzzanca)        A saved sound, MIDI or serial device, Local IP or matrix that isn't there now stays
                               chosen when you open an item, event or the Options, and is shown as "(not connected)" or
                               "(missing)" (issue #240)
    -bug (ryanbuzzanca)        Opening an item or an output process with more channels than the controllers have now,
                               for example with a new xlights_networks.xml, no longer cuts its number of channels
                               (issue #267)
    -bug (ryanbuzzanca)        An item added to a playlist step goes behind the items with the same priority. The
                               other items keep their order (issue #244)
    -bug (ryanbuzzanca)        An ESEQ item keeps its blend mode when you look at it in the playlist editor, and can
                               use all blend modes that an FSEQ item has (issue #245)
    -bug (ryanbuzzanca)        A show that still has a PJLink item no longer waits at a message box when it loads. The
                               status bar and the log say which playlist and step need a projector item instead
                               (issue #246)
    -bug (derwin)              Editing a playlist with two or more "every step" steps no longer loses one of them

2026.09  Dec 15, 2026
    -change (derwin)           Linux: xSchedule and its plugins log to ~/.local/state/xSchedule (or
                               $XDG_STATE_HOME/xSchedule) instead of /tmp, so the logs survive a reboot (issue #46)
    -bug (derwin)              Output processing: Remap's To Channel works in any start channel format, such
                               as #2:1 or >Controller:1, not only as a plain channel number (issue #56)
    -bug (derwin)              Output processing: unticking Enabled now turns off Remap, Reverse, Set, Sustain
                               and Exclude Dim, as it already did for the others (issue #55)
    -bug (derwin)              Test playlist item: the Value 1, Value 2 (the default) and None-A-B-C-All modes
                               output their pattern instead of nothing (issue #57)
    -bug (derwin)              Button hotkeys: Z and 9 can be picked, "(none)" removes a hotkey, and the blank
                               entry is now labelled Space, the key it sets (issue #58)
    -bug (derwin)              SMS plugin: the blacklist, phone blacklist and whitelist load however xSchedule
                               is started. Copies in the show folder are used first, and Linux now installs
                               them (issue #62)
    -bug (derwin)              SMS plugin: a magic word with capital letters now matches, and a text matches
                               whatever its case, spaces or closing ".", "!" or "?" (issue #61)
    -bug (derwin)              Remote Falcon: the effect modes "Immediate Looped" and "Immediate If Idle" were
                               labelled the wrong way round. A saved mode keeps doing what it did, so check the
                               setting if you picked one of these two (issue #53)
    -bug (derwin)              Remote Falcon: "Clear Remote Falcon queue on start" is remembered, instead of
                               turning itself back on each time the plugin starts (issue #54)
    -bug (derwin)              Schedule dialog: Ok stays greyed out while the On or Off time is empty or not a
                               time, instead of quietly keeping the old time
    -bug (derwin)              Schedule dialog: typing a new On or Off time no longer shrinks the dialog and
                               scrolls the field out of reach (issue #69)
    -bug (ryanbuzzanca)        Playlist editor: Delete keeps your place in the list, also when you answer No (issue #257)

2026.08  Dec 8, 2026
    -change (jbd/derwin)       Settings are kept in settings.json in %APPDATA%\xSchedule (~/.config/xSchedule
                               on Linux) instead of the registry. The first start copies them over and leaves
                               the registry as it was, so an older version still finds them (issue #38)
    -bug (derwin)              Remote Falcon and SMS plugins: closing the window no longer stops the show while
                               the "Turn off?" question waits for an answer
    -bug (derwin)              Schedule dialog: the fields scroll when it is taller than the screen, so Ok and
                               Cancel stay in view (issue #32)
    -bug (derwin)              Check Schedule results and View Log open in your default app for the file instead
                               of the registered Notepad command, which fails on some Windows 11 PCs with
                               "Microsoft.UI.Windowing.Core.dll was not found" (issue #31)
    -bug (derwin)              Windows: audio and video files with accented characters in their names
                               (e.g. Michael Bublé) now play (issue #47)
    -change (derwin)           Built against xLights 2026.22 and wxWidgets 3.4; controller definitions
                               resynced with it

2026.07  Nov 30, 2026
    -enh (jbd/dkulp)           Schedules: start and end dates can follow a holiday plus an offset, with a
                               holiday country option
    -enh (jbd/dkulp)           Schedules: skip dates, a "stop at end of loop" off time option and a preview of
                               the next runs
    -enh (jbd/dkulp)           Back up the show before each save, with File > Restore from Backup
    -enh (jbd)                 Main window: Upcoming tab listing when each schedule next runs, and a playlist
                               tree filter
    -enh (jbd/dkulp)           Calendar tab: a month of nights showing which schedules start each night,
                               with holidays, skipped nights and overlaps; open a night for its song by song
                               play-by-play and timing problems (runs late, starts late, cut off, dark),
                               double-click a schedule to edit it, right-click a night to add a schedule for
                               it; Check Season lists nights without a show, clashes, skipped nights and
                               timing problems over a range of nights; also a web interface page, where a
                               night can be opened too
    -enh (jbd/dkulp)           Main window toolbar: prior step, play/pause, stop and next step buttons; user
                               buttons show the colour chosen for them
    -enh (jbd/dkulp)           Events list shows each event's action; playlist editor marks missing files and
                               has an Add Item button
    -enh (jbd/dkulp)           Closing a plugin window can turn the plugin off
    -enh (jbd/dkulp)           Remote Falcon and SMS plugins follow Windows dark mode
    -enh (jbd/dkulp)           Controller list keeps its size across restarts
    -enh (jbd/dkulp)           Events and Virtual Matrices dialogs remember their size
    -enh (jbd/dkulp)           Options: other location by latitude and longitude for sun based schedule times
    -enh (jbd/dkulp)           Schedule on and off times can be dawn or dusk (civil twilight) as well as
                               sunrise and sunset
    -enh (jbd/dkulp)           New commands to play a playlist next (when the current step ends) or now and
                               then resume or restart what it interrupted; also in the web interface playlist
                               menus
    -enh (jbd/dkulp)           Branch playlist item: picks the next step by time of day or every nth loop, or
                               plays another playlist and carries on
    -enh (jbd/dkulp)           Options > Log file: normal, errors and warnings only, or off
    -enh (jbd/dkulp)           The log is written on a background thread so a slow disk can't hold up the
                               show; repeated lines are folded
    -enh (jbd/dkulp)           Web interface: volume and brightness controls on phones, as sliders
    -enh (jbd/dkulp)           Log: each line names its thread; commands are logged with who sent them; a
                               health line every 10 minutes; a warning when the show stops running frames
                               for half a second or more, saying what it was busy with; a listener that
                               can't start is reported once instead of every 30 seconds
    -enh (rdkbob)              FPP sync: send media sync for steps without an fseq (eg audio only)
    -enh (dkulp)               Options: "Check for updates at startup" can be turned off, so an unattended show
                               PC isn't stopped by the update prompt (issue #15)
    -enh (dkulp)               Linux: an arm64 (aarch64) AppImage, e.g. for a Raspberry Pi 5; update checks
                               offer the AppImage for the machine's architecture
    -change (jbd/dkulp)        Event editor: Trigger and Action headings with OK/Cancel at the bottom; the
                               FPP event points to FPPCommandPreset; SMS settings and simple playlist editor
                               labels and button layout tidied
    -change (dkulp)            Built against xLights 2026.21; controller definitions resynced with it; Linux
                               requires Ubuntu 24.04 or newer
    -change (jbd/dkulp)        Web interface: update jQuery, Bootstrap and DataTables
    -change (jbd/dkulp)        Overnight schedules check day of week and every Nth day against the night they
                               started on
    -change (jbd/dkulp)        Web and API requests are only logged at debug level; the log keeps 3 old files
                               instead of 10
    -change (dkulp)            Web interface: the "allow unauthenticated pages" guest token only lists and
                               presses GB_ buttons; pages from other sites can't use the API or websockets;
                               repeated failed logins are locked out for a while
    -change (dkulp)            Plugins are only loaded from the install folder and the top of the show folder,
                               not its subfolders
    -change (dkulp)            Run process: \n, \t and \\ in the command are no longer turned into control
                               characters; quotes, & | < > and similar are removed from substituted names
                               and song tags
    -bug (DPattee)             Fix "Ignore this version" on the update available dialog
    -bug (dkulp)               Web server could serve files from outside the web folder
    -bug (jbd/dkulp)           Web server: a slow, flooding or disconnected client no longer stalls the show
                               or uses up every connection; requests split across packets and large
                               websocket messages handled
    -bug (dkulp)               Web API: stash keys could read and write files outside the show folder; the
                               xyzzy game and status updates worked without logging in; Set pixel range with
                               a bad channel count crashed
    -bug (jbd)                 Web interface: polling fallback stopped, plugin pages didn't load on Linux,
                               Buttons plugin broke with the socket down
    -bug (dkulp)               Web interface: Buttons and Test plugin pages didn't load on Linux
    -bug (jbd/dkulp)           Web interface and API: names with quotes, <, & or = broke pages, commands and
                               replies (and could run script), including SMS messages; pages redrew every
                               100ms, plugin page timers kept running, Back button and Enter on login
    -bug (jbd/dkulp)           Main window, playlist editor and plugin windows opened at the wrong size after
                               a display scaling change and could be smaller than their contents; the main
                               window could be dragged narrower than its toolbar and the playlist pane
                               narrower than its buttons; running playlist headings cut off at high DPI
    -bug (jbd)                 Main window status colours unreadable in dark mode
    -bug (dkulp)               Output processing: Reverse did nothing, Dim White gave garbage until restart,
                               Dim exclusions dimmed the wrong channels, Three to four colours wrong
    -bug (jbd/dkulp)           Output processing list unreadable in dark mode; dragging a row corrupted its
                               settings
    -bug (jbd/dkulp)           One failed command made later commands report failure; Cancel in the schedule
                               dialog still applied changes
    -bug (jbd/dkulp)           Playlist stop and resume, "play n times" step loops, the "Play specified
                               playlist n times" command playing only once, Max Loops 1 looping forever,
                               event steps starting on step 1
    -bug (jbd/dkulp)           One output that wouldn't open (e.g. an unplugged USB DMX adapter) stopped all
                               output to lights; it is now skipped and logged
    -bug (jbd/dkulp)           Fire every N minutes fired one interval late; next scheduled run only looked 7
                               days ahead
    -bug (jbd/dkulp)           Output stopped for an hour when daylight saving ended; leaks and clock wraps in
                               shows left running for weeks
    -bug (jbd/dkulp)           Run process with wait, error message boxes and loading the next song no longer
                               stall output
    -bug (jbd/dkulp)           FSEQ items and output processes could go past the end of their data; FSEQ
                               without audio ran slow on a busy PC; Fade item ignored its start channel
    -bug (jbd/dkulp)           Matrices built from layouts saved by current xLights were empty; Windows plugin
                               scan tried to load FFmpeg and curl DLLs
    -bug (jbd/dkulp)           Events from listeners ran on background threads; timecode, MQTT, LOR and serial
                               listeners used a full CPU core; listeners now retry if they can't start
    -bug (jbd/dkulp)           FPP master sync with more than one FPP mode, FPP command events, FPP Event item
                               method
    -bug (jbd/dkulp)           Remote Falcon plugin could hang xSchedule
    -bug (jbd/dkulp)           Test item name never shown; FSEQ & Video tab label; missing dialog titles
    -bug (jbd/dkulp)           Linux: make install didn't install the controller definitions
    -bug (dkulp)               Linux: Remote Falcon and SMS plugins crashed xSchedule at startup (and Remote
                               Falcon couldn't load); they now open their windows and xSchedule exits normally
    -bug (dkulp)               Malformed E1.31, Art-Net, OSC, MQTT and FPP packets could crash xSchedule;
                               E1.31 events on channels 497-512 never fired; OSC parameters after a string
                               were misread; MQTT messages arriving together or split up were missed
    -bug (dkulp)               Crash turning off Art-Net or MIDI timecode master while playing; Art-Net
                               timecode sent the wrong frame number
    -bug (dkulp)               Crashes when a Dim, Test, Colour Organ, Microphone, Text or Screen Map item,
                               a virtual matrix or test mode used channels outside the outputs, when matrices
                               were edited while a Text item played, or with a 0ms test interval
    -bug (dkulp)               Crashes sending long MQTT messages and loading corrupt ESEQ files; a step
                               shorter than one frame stalled its playlist
    -bug (dkulp)               Projector items: PJLink password login, TCP data and no longer pausing the show
    -bug (dkulp)               FSEQ & Video items didn't fade in or out; Test item None-A-B-C-All never lit
                               everything
    -bug (dkulp)               Closing xSchedule or changing show folder asks to save before shutting
                               anything down, and the close button can cancel
    -bug (dkulp)               Remote Falcon controlled the schedule from background threads (possible crash
                               during a show); plugin web replies could return garbage
    -bug (dkulp)               SMS plugin: a message containing \u stopped messages arriving; the profanity
                               filter could be bypassed; voip.ms sending fixed and its password not logged
    -bug (dkulp)               Repeating ("fire every ...") schedules skipped their next firing after waiting
                               behind a graceful interruption or a higher priority schedule, and ignored their
                               loop, shuffle and max loops settings after the first firing
    -bug (dkulp)               Schedule dialog: a fire frequency not in the list was saved back as "Fire once"
    -bug (dkulp)               Playlist items and other show entries made by a newer xSchedule are no longer
                               lost when the show is saved (they are kept but not played)
    -bug (dkulp)               Remote Falcon graceful requests: the next scheduled song started for a moment
                               before the request and later resumed part way through; it now waits and plays
                               from the start after the request (issue #12)
    -bug (dkulp)               Possible crash on timecode sync while the playing playlist was open in the
                               editor with "every step" steps

2026.06  Aug 25, 2026
    -bug (derwin)              Fix standalone installer missing the controllers folder, causing "Controllers folder not found" errors and controllers not being recognised

2026.05  May 11, 2026
    -bug (derwin)              Fixes for spdlog changes
    -bug (derwin)              Handle time changes better
    -enh (derwin)              Add check for updates and download of updates
    -enh (derwin)              Handle https setups

