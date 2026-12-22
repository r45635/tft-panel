// The string table: X(id, English, French) for the screens, P(id, English, French) for the web
// pages (their templates say `%Id%`). Included by i18n.h and i18n.cpp only.
// French: vous or neutral imperatives, a no-break space (U+00A0) before ? ! : ; and %, and the
// typographic apostrophe (’), which also keeps page strings safe inside the pages' JavaScript quotes.
// Every language of an id takes the same printf arguments and as many lines (test/test_i18n).
// The serial console and the logs stay English: only what a screen or a page shows is here.

// Shared
X(Close, "Close", "Fermer")
X(Cancel, "Cancel", "Annuler")
X(Restart, "Restart", "Redémarrer")
X(Done, "Done", "Terminé")
X(Show, "Show", "Afficher")
X(Open, "Open", "Ouvrir")
X(Choose, "Choose", "Choisir")
X(Off, "Off", "Désactivé")
X(Searching, "searching...", "recherche…")

// Settings screen
X(Settings, "Settings", "Réglages")
X(PageAddress, "%s at %s  -  addresses and feeds are typed there, with the code this screen shows.",
  "%s, à l’adresse %s  -  adresses et flux se saisissent sur cette page, avec le code affiché ici.")
X(SourceAutoSub, "Looks for a music server and a TextFromTrack companion at every start.",
  "Cherche un serveur de musique et un compagnon TextFromTrack à chaque démarrage.")
X(SourceAutoSubHeos,
  "Looks for a music server and a TextFromTrack companion at every start, and follows the hi-fi (HEOS) "
  "while it plays and the server does not.",
  "Cherche un serveur de musique et un compagnon TextFromTrack à chaque démarrage, et suit la chaîne "
  "(HEOS) quand elle joue et que le serveur ne joue pas.")
X(SourceHeosSub,
  "The hi-fi says what it plays, whoever sends it: Spotify Connect, AirPlay, Bluetooth, a radio. "
  "Lyrics come from the Lyrics setting.",
  "La chaîne dit ce qu’elle joue, d’où que ça vienne : Spotify Connect, AirPlay, Bluetooth, une radio. "
  "Les paroles viennent du réglage Paroles.")
X(MusicFromSub,
  "The companion reads your own files and ranks what it finds. Direct talks to the music server "
  "itself, with nothing in between.",
  "Le compagnon lit vos propres fichiers et classe ce qu’il trouve. En direct, le panneau parle au "
  "serveur de musique lui-même, sans intermédiaire.")
X(LyricsNotLooked, "No lyrics are looked up.", "Aucune recherche de paroles.")
X(LyricsLookedOn, "Looked up on %s.", "Recherchées sur %s.")
X(LyricsLookedOnCompanion, "Looked up on a TextFromTrack companion found on the network.",
  "Recherchées sur un compagnon TextFromTrack trouvé sur le réseau.")
X(SourceAutoTitle, "Find it by itself?", "Chercher tout seul ?")
X(SourceDirectTitle, "Talk to the music server?", "Passer par le serveur de musique ?")
X(SourceHeosTitle, "Follow the hi-fi?", "Suivre la chaîne ?")
X(SourceCompanionTitle, "Use the companion?", "Utiliser le compagnon ?")
X(BoxElsewhereTitle, "%s plays something else. Follow it?", "%s joue autre chose. Le suivre ?")
X(SourceHeosText,
  "The panel restarts and asks a HEOS player (Denon, Marantz) on the network what it plays, from any "
  "service. Lyrics come from wherever the Lyrics setting points.",
  "Le panneau redémarre et demande à un lecteur HEOS (Denon, Marantz) du réseau ce qu’il joue, quel que "
  "soit le service. Les paroles viennent de la source choisie dans le réglage Paroles.")
X(SourceAutoText,
  "The panel restarts and looks for both. A music server is used for the music, and a companion, if "
  "there is one, for the lyrics.",
  "Le panneau redémarre et cherche les deux. Un serveur de musique sert pour la musique, et un "
  "compagnon, s’il y en a un, pour les paroles.")
X(SourceAutoTextHeos,
  "The panel restarts and looks for both. A music server is used for the music, and a companion, if "
  "there is one, for the lyrics. A HEOS player is followed while it plays and the server does not.",
  "Le panneau redémarre et cherche les deux. Un serveur de musique sert pour la musique, et un "
  "compagnon, s’il y en a un, pour les paroles. Un lecteur HEOS est suivi quand il joue et que le "
  "serveur ne joue pas.")
X(SourceDirectText,
  "The panel restarts, finds the server itself and asks you to enable it there once. Lyrics then come "
  "from wherever the Lyrics setting points.",
  "Le panneau redémarre, trouve lui-même le serveur et vous demande une fois de l’y autoriser. Les "
  "paroles viennent alors de la source choisie dans le réglage Paroles.")
X(SourceCompanionText,
  "The panel restarts and looks for the TextFromTrack companion on the network, which is the only "
  "source that reads the lyrics already in your own files.",
  "Le panneau redémarre et cherche le compagnon TextFromTrack sur le réseau : c’est la seule "
  "source qui lit les paroles déjà présentes dans vos propres fichiers.")
X(ForgetWifiTitle, "Forget Wi-Fi?", "Oublier le Wi-Fi ?")
X(ForgetWifiText, "The panel leaves this network and shows its setup QR codes again.",
  "Le panneau quitte ce réseau et affiche de nouveau ses QR codes d’installation.")
X(Forget, "Forget", "Oublier")
X(Language, "Language", "Langue")
X(LanguageChoices, "English\nFrançais", "English\nFrançais")
// Shown in the language chosen, so that whoever reads it can read it.
X(LanguageTitle, "Switch to English?", "Passer en français ?")
X(LanguageText, "The panel restarts in English.", "Le panneau redémarre en français.")
X(Brightness, "Brightness", "Luminosité")
X(Warmth, "Colour warmth", "Chaleur des couleurs")
X(WarmthSub, "Warmer counters the panel's bluish white.", "Plus chaud, il corrige le blanc bleuté de l’écran.")
X(SleepTimer, "Sleep timer", "Minuterie")
X(WakeUp, "Wake-up", "Réveil")
X(NightScreen, "Night screen", "Écran de nuit")
X(NightScreenSub, "Dimmer and warmer from that hour until 7:00.",
  "Plus sombre et plus chaud de cette heure jusqu’à 7:00.")
X(NightChoices, "Off\nFrom 21:00\nFrom 22:00\nFrom 23:00\nFrom 0:00",
  "Désactivé\nDès 21:00\nDès 22:00\nDès 23:00\nDès 0:00")
X(ScreenOff, "Screen off after", "Écran éteint après")
X(ScreenOffSub, "Dims after 1 min without playback, then turns off. A touch wakes it.",
  "S’assombrit après 1 min sans lecture, puis s’éteint. Touchez-le pour le réveiller.")
X(SleepChoices, "Never\n5 min\n10 min\n30 min\n60 min", "Jamais\n5 min\n10 min\n30 min\n60 min")
X(LyricsAhead, "Lyrics ahead by", "Avance des paroles")
X(LyricsAheadSub, "Shows each line slightly before it is sung.",
  "Affiche chaque ligne un peu avant qu’elle soit chantée.")
X(Backdrop, "Blurred cover behind the lyrics", "Pochette floutée derrière les paroles")
X(SmoothScroll, "Smooth lyrics scroll", "Défilement fluide des paroles")
X(ClockIdle, "Clock when nothing plays", "Horloge quand rien ne joue")
X(FollowTv, "Follow the TV on the hi-fi", "Suivre la télé sur la chaîne")
X(TimeZone, "Time zone", "Fuseau horaire")
X(TzNames,
  "US Eastern\nUS Central\nUS Mountain\nUS Arizona\nUS Pacific\nUK, Ireland, Portugal\nCentral Europe (Paris)\n"
  "Eastern Europe\nJapan\nAustralia East\nUTC",
  "États-Unis Est\nÉtats-Unis Centre\nÉtats-Unis Rocheuses\nÉtats-Unis Arizona\nÉtats-Unis Pacifique\n"
  "Londres, Dublin, Lisbonne\nEurope centrale (Paris)\nEurope de l’Est\nJapon\nAustralie Est\nUTC")
X(TzCustom, "Custom", "Personnalisé")
X(ColourTest, "Colour test", "Mire de couleurs")
X(ColourTestSub, "White, greys and colours, to set the warmth by eye.",
  "Blanc, gris et couleurs, pour régler la chaleur à l’œil.")
X(WarmthValue, "Warmth %d %%", "Chaleur %d %%")
X(ColWhite, "White", "Blanc")
X(ColRed, "Red", "Rouge")
X(ColGreen, "Green", "Vert")
X(ColBlue, "Blue", "Bleu")
X(ColYellow, "Yellow", "Jaune")
X(ColCyan, "Cyan", "Cyan")
X(ColMagenta, "Magenta", "Magenta")
X(ColSkin, "Skin", "Peau")
X(ColOlive, "Olive", "Olive")
X(MusicFrom, "Music from", "Source de la musique")
X(SourceChoices, "Whatever it finds\nTextFromTrack companion\nThe music server, directly",
  "Ce qu’il trouve\nCompagnon TextFromTrack\nLe serveur de musique, en direct")
X(SourceChoiceHeos, "\nThe hi-fi itself (HEOS)", "\nLa chaîne elle-même (HEOS)")
X(Lyrics, "Lyrics", "Paroles")
X(LyricsChoices, "A companion on the network\nNo lyrics", "Un compagnon sur le réseau\nPas de paroles")
X(Zone, "Zone", "Zone")
X(ZoneSub, "Which Roon zone the panel follows.", "La zone Roon que suit le panneau.")
X(WifiTitle, "Wi-Fi  %s", "Wi-Fi  %s")
X(NotSet, "(not set)", "(aucun)")
X(ChangeEllipsis, "Change...", "Changer…")
X(ForgetEllipsis, "Forget...", "Oublier…")
X(SettingsPage, "Settings page", "Page de réglages")
X(QrCode, "QR code", "QR code")
X(LinkRow, "TextFromTrack account", "Compte TextFromTrack")
X(LinkRowSub, "Lyrics with your own account", "Les paroles avec votre propre compte")
X(LinkButton, "Link…", "Lier…")
X(LinkAsking, "Asking TextFromTrack…", "Demande à TextFromTrack…")
X(LinkScan, "Scan with your phone, sign in and accept.\nCode %s", "Scannez avec votre téléphone, connectez-vous et acceptez.\nCode %s")
X(LinkDone, "Linked. Lyrics now use your account.", "Lié. Les paroles utilisent maintenant votre compte.")
X(LinkExpired, "The code has expired. Try again.", "Le code a expiré. Réessayez.")
X(LinkFailed, "TextFromTrack did not answer (%s).", "TextFromTrack n’a pas répondu (%s).")
X(Firmware, "Firmware", "Logiciel")
X(FirmwareTitle, "Firmware  %s", "Logiciel  %s")
X(CheckNow, "Check now", "Vérifier")
X(About, "About", "À propos")
X(FwIdle, "Checks for updates by itself every day.", "Cherche lui-même les mises à jour chaque jour.")
X(FwChecking, "Checking for updates...", "Recherche de mises à jour…")
X(FwUpToDate, "Up to date", "À jour")
X(FwUpToDateLatest, "Up to date (latest %s)", "À jour (dernière : %s)")
X(FwAvailable, "%s is available.", "%s est disponible.")
X(FwDownloading, "Downloading %s... %d %%", "Téléchargement de %s… %d %%")
X(FwInstalled, "Installed, restarting...", "Installé, redémarrage…")
X(FwFailed, "Last attempt failed: %s", "La dernière tentative a échoué : %s")
X(FwInstall, "Install %s", "Installer %s")
X(AboutText,
  "TFT Panel on %s\n%s.local  (%s)\nMusic server %s\nFree internal RAM %u KB\nSource, guide and releases: "
  "github.com/r45635/tft-panel",
  "TFT Panel sur %s\n%s.local  (%s)\nServeur de musique %s\nRAM interne libre %u Ko\nCode, guide et "
  "versions : github.com/r45635/tft-panel")
X(WakeNextSkipped, ", next one skipped", ", le prochain sauté")
X(DaysOnce, "once", "une fois")
X(DaysEveryDay, "every day", "tous les jours")
X(DaysWeekdays, "weekdays", "en semaine")
X(DaysWeekends, "weekends", "le week-end")
X(DaysSome, "some days", "certains jours")
X(TimerAfterSong, "Pause after this song", "Pause après ce morceau")
X(TimerPausing, "Pausing", "Mise en pause")
X(TimerPauseIn, "Pause in %d min", "Pause dans %d min")

// Main screen: setup, zones, volume, lyrics timing, OTA, lyrics, clock
X(SetupTitle, "Set up TFT Panel", "Installer TFT Panel")
X(SetupStep1, "1. Scan to join the panel's Wi-Fi", "1. Scannez pour rejoindre le Wi-Fi du panneau")
X(SetupStep2, "2. Scan to open the setup page", "2. Scannez pour ouvrir la page d’installation")
X(SetupHere, "Set up on this screen", "Installer depuis cet écran")
X(SetupByHand, "Or join by hand:\n\nNetwork\n%s\n\nPassword\n%s\n\nthen open\n%s",
  "Ou à la main :\n\nRéseau\n%s\n\nMot de passe\n%s\n\npuis ouvrez\n%s")
X(ZoneTheMusic, "The music", "La musique")
X(ZoneSameMusic, "the same music", "la même musique")
X(ZoneThisZone, "this zone", "cette zone")
X(ZoneQuoted, "“%s”", "« %s »")
X(ZoneMoveTitle, "Move the music to %s?", "Déplacer la musique vers %s ?")
X(ZoneMoveLine, "%s goes on there at the same point, and is paused in %s.",
  "%s y reprend au même endroit, et se met en pause dans %s.")
X(ZoneMoveYes, "  Move it", "  La déplacer")
X(ZoneJoinTitle, "Play in %s too?", "Jouer aussi dans %s ?")
X(ZoneJoinLine, "%s joins %s: both play %s.", "%s rejoint %s : les deux jouent %s.")
X(ZoneJoinYes, "  Group them", "  Les grouper")
X(ZoneSplitTitle, "Ungroup these speakers?", "Dégrouper ces enceintes ?")
X(ZoneSplitLine, "%s go back to a zone each.", "%s retrouvent chacune leur zone.")
X(Ungroup, "Ungroup", "Dégrouper")
X(ZoneIsPaused, "%s is paused in %s.", "%s est en pause dans %s.")
X(ZoneIsPlaying, "%s is playing in %s.", "%s joue dans %s.")
X(ZoneMoveHere, "  Move it here", "  La déplacer ici")
X(ZonePlayHereToo, "  Play here too", "  Jouer ici aussi")
X(ZoneFollowAuto, "Follow the playing zone (auto)", "Suivre la zone qui joue (auto)")
X(VolumeTitle, "Volume  -  %s", "Volume  -  %s")
X(Muted, "muted", "muet")
X(Mute, "Mute", "Couper le son")
X(MuteButton, "  Mute", "  Couper le son")
X(UnmuteButton, "  Unmute", "  Remettre le son")
X(InSync, "In sync", "Synchronisé")
X(OffsetLater, "%.2f s later", "%.2f s plus tard")
X(OffsetEarlier, "%.2f s earlier", "%.2f s plus tôt")
X(OffsetTitle, "Lyrics timing for this track", "Synchronisation des paroles de ce morceau")
X(Earlier, "Earlier", "Plus tôt")
X(Later, "Later", "Plus tard")
X(Reset, "Reset", "Remettre à zéro")
X(CodePrompt, "This panel's web page\n\nType this code there to allow the change (valid 5 minutes):",
  "Page web de ce panneau\n\nSaisissez-y ce code pour autoriser la modification (valable 5 minutes) :")
X(InstallNow, "Install now", "Installer maintenant")
X(OtaBadge, " Update %s", " Mise à jour %s")
X(OtaConfirm,
  "Install TFT Panel %s?\n\nIt downloads in about a minute, then the panel restarts. If the new version "
  "does not start properly, the panel goes back to %s by itself.",
  "Installer TFT Panel %s ?\n\nLe téléchargement prend environ une minute, puis le panneau redémarre. "
  "Si la nouvelle version ne démarre pas correctement, le panneau revient tout seul à %s.")
X(OtaUpdating, "Updating to %s\nDo not unplug the panel", "Mise à jour vers %s\nNe débranchez pas le panneau")
X(OtaFailed, "Update failed: %s\n\nStill running %s.", "La mise à jour a échoué : %s\n\nToujours en %s.")
X(LyricsLooking, "Looking for lyrics...", "Recherche des paroles…")
X(Instrumental, "Instrumental", "Instrumental")
X(LyricsNotFound, "No lyrics found for this track", "Aucune parole trouvée pour ce morceau")
X(LyricsUnavailable, "Lyrics unavailable: %s", "Paroles indisponibles : %s")
X(ClockPaused, "Paused  -  ", "En pause  -  ")
X(ClockWake, "   ·   wake-up %s", "   ·   réveil %s")
X(WeatherRange, "%d to %d °C today", "%d à %d °C aujourd’hui")
// Capitalised: the clock's date starts with the day.
X(DayNames, "Sunday\nMonday\nTuesday\nWednesday\nThursday\nFriday\nSaturday",
  "Dimanche\nLundi\nMardi\nMercredi\nJeudi\nVendredi\nSamedi")
// Inside a sentence ("Rings Saturday at 7:30").
X(DayNamesInLine, "Sunday\nMonday\nTuesday\nWednesday\nThursday\nFriday\nSaturday",
  "dimanche\nlundi\nmardi\nmercredi\njeudi\nvendredi\nsamedi")
X(MonthNames, "January\nFebruary\nMarch\nApril\nMay\nJune\nJuly\nAugust\nSeptember\nOctober\nNovember\nDecember",
  "janvier\nfévrier\nmars\navril\nmai\njuin\njuillet\naoût\nseptembre\noctobre\nnovembre\ndécembre")
X(MonthShort, "Jan\nFeb\nMar\nApr\nMay\nJun\nJul\nAug\nSep\nOct\nNov\nDec",
  "janv.\nfévr.\nmars\navr.\nmai\njuin\njuil.\naoût\nsept.\noct.\nnov.\ndéc.")
// The first day of a month in a date ("1er novembre").
X(DayOne, "1", "1er")

// Sleep timer page
X(SlpOffBig, "Off", "Arrêt")
X(SlpOffDot, "Off.", "Désactivée.")
X(SlpOffLast, "Off. Last time: %d min.", "Désactivée. La dernière fois : %d min.")
X(SlpTurnRing, "Turn the ring, or pause the music in...", "Tournez l’anneau, ou mettez en pause dans…")
X(SlpPausingBack, "Pausing; the volume comes back in a moment.", "Mise en pause ; le volume revient dans un instant.")
X(SlpOnceSongEnds, "Pausing once this song ends.", "Pause à la fin de ce morceau.")
X(SlpPauseInAfter, "Pause in %d min, after that song.", "Pause dans %d min, après ce morceau.")
X(SlpPauseIn, "Pause in %d min.", "Pause dans %d min.")
X(SlpSong, "Let the song finish first", "Finir d’abord le morceau")
X(SlpDark, "No light: black 10 s after a touch", "Sans lumière : noir 10 s après un toucher")
X(SlpHifiOff, "Then turn the hi-fi off", "Puis éteindre la chaîne")
X(SlpMore, "+15 min", "+15 min")
X(Stop, "Stop", "Arrêter")
X(SlpWake, "Wake-up %s", "Réveil %s")
X(TimerNone, "Off", "Aucune")

// Wake-up page
X(WakeOffLower, "off", "désactivé")
X(WakeSkippedSuffix, " skipped", " sauté")
X(WakeSoonSkipped, " (skipped)", " (sauté)")
X(WakeOffSwitch, "Off: turn it on with the switch", "Désactivé : activez-le avec l’interrupteur")
X(WakeWaitTime, "Waiting for the time from the network", "En attente de l’heure du réseau")
X(WakeSkippedNoRing, "Skipped: it will not ring", "Sauté : il ne sonnera pas")
X(WakeNoDay, "No day chosen: it will not ring", "Aucun jour choisi : il ne sonnera pas")
X(Today, "today", "aujourd’hui")
X(Tomorrow, "tomorrow", "demain")
X(WakeNextSkippedPrefix, "Next one skipped. ", "Le prochain est sauté. ")
X(WakeRingsAt, "Rings %s at %u:%02u", "Sonne %s à %u:%02u")
X(WakeThenOff, ", then off", ", puis s’arrête")
X(WakeUpTo, "Up to %s: forget", "Jusqu’à %s : oublier")
X(WakeUpToFound, "Up to the volume it finds", "Jusqu’au volume trouvé")
X(WakeSkipUndo, "Next one skipped: undo", "Prochain sauté : annuler")
X(WakeSkipNext, "Skip the next one", "Sauter le prochain")
X(WakeZoneHad, "What the zone had", "Ce que la zone jouait")
X(WakeRadioBackup, ", radio backup", ", radio en secours")
X(WakeMusicPrompt, "Music to wake up to: a playlist, an album, an artist or a track",
  "Musique du réveil : une playlist, un album, un artiste ou un morceau")
X(WakeMusicEmpty, "Empty: what the zone had", "Vide : ce que la zone jouait")
X(NotFoundSuffix, " (not found)", " (introuvable)")
X(NoZone, "No zone", "Aucune zone")
X(WakeOnce, "Once", "Une fois")
X(WakeDaily, "Every day", "Quotidien")
X(WakeWeekdays, "Weekdays", "Semaine")
X(WakeWeekends, "Weekends", "Week-end")
X(GoodMorning, "Good morning", "Bonjour")
X(WakePlaying, "The wake-up is playing, the volume rising.", "Le réveil joue, le volume monte.")
X(LetItPlay, "Let it play", "Laisser jouer")
// A firmware sent from the page has no version yet: whole sentences, not a frame around a name.
X(OtaUpdatingSent, "Installing the firmware you sent\nDo not unplug the panel",
  "Installation du logiciel envoyé\nNe débranchez pas le panneau")
X(FwReceiving, "Receiving the firmware you sent... %d %%", "Réception du logiciel envoyé… %d %%")

// Library and queue (what the music server calls its own items and actions stays as it says)
X(Loading, "Loading...", "Chargement…")
X(ShowMore, "Show more (%d left)", "Afficher plus (%d restants)")
X(NothingHere, "Nothing here", "Rien ici")
X(Search, "Search", "Rechercher")
X(Browse, "Browse", "Parcourir")
X(SearchHint, "Artist, album, track...", "Artiste, album, morceau…")
X(PlaysOn, "Plays on: %s", "Joue sur : %s")
X(NoZonePick, "No zone: pick one in the controls bar", "Aucune zone : choisissez-en une dans la barre de commandes")
X(UpNext, "Up next", "À suivre")
X(NowPlaying, "Now playing", "En cours")
X(QueueEmpty, "Nothing in the queue", "La file d’attente est vide")
X(Queue, "Queue", "File d’attente")

// Wi-Fi screen
X(WifiExcellent, "Excellent", "Excellent")
X(WifiGood, "Good", "Bon")
X(WifiFair, "Fair", "Moyen")
X(WifiWeak, "Weak", "Faible")
X(WifiSaved, "Saved. The panel restarts and joins\n%s", "Enregistré. Le panneau redémarre et rejoint\n%s")
X(WifiPassLength, "A Wi-Fi password is 8 to 63 characters.", "Un mot de passe Wi-Fi fait de 8 à 63 caractères.")
X(WifiPassFor, "Password for %s", "Mot de passe de %s")
X(Hide, "Hide", "Masquer")
X(WifiOpen, "  -  open", "  -  ouvert")
X(WifiSecured, "  -  secured", "  -  sécurisé")
X(WifiLooking, "Looking for networks...", "Recherche des réseaux…")
X(WifiNone, "No network heard. Move the panel closer to the router, then refresh.",
  "Aucun réseau capté. Rapprochez le panneau du routeur, puis actualisez.")
X(WifiChoose, "Choose your Wi-Fi", "Choisissez votre Wi-Fi")
X(WifiNote, "2.4 GHz networks. Hidden network: use the setup page on a phone.",
  "Réseaux 2,4 GHz. Réseau masqué : utilisez la page d’installation sur un téléphone.")
X(Password, "Password", "Mot de passe")
X(Back, "Back", "Retour")
X(Connect, "Connect", "Se connecter")

// Weather, WMO 4677 as Open-Meteo uses it
X(WxClear, "Clear", "Dégagé")
X(WxMainlyClear, "Mainly clear", "Plutôt dégagé")
X(WxPartlyCloudy, "Partly cloudy", "Partiellement nuageux")
X(WxOvercast, "Overcast", "Couvert")
X(WxFog, "Fog", "Brouillard")
X(WxDrizzle, "Drizzle", "Bruine")
X(WxFreezingDrizzle, "Freezing drizzle", "Bruine verglaçante")
X(WxLightRain, "Light rain", "Pluie faible")
X(WxRain, "Rain", "Pluie")
X(WxHeavyRain, "Heavy rain", "Forte pluie")
X(WxFreezingRain, "Freezing rain", "Pluie verglaçante")
X(WxLightSnow, "Light snow", "Neige faible")
X(WxSnow, "Snow", "Neige")
X(WxHeavySnow, "Heavy snow", "Forte neige")
X(WxSnowGrains, "Snow grains", "Neige en grains")
X(WxShowers, "Showers", "Averses")
X(WxHeavyShowers, "Heavy showers", "Fortes averses")
X(WxSnowShowers, "Snow showers", "Averses de neige")
X(WxThunderstorm, "Thunderstorm", "Orage")
X(WxThunderstormHail, "Thunderstorm with hail", "Orage avec grêle")
X(WxNoPlace, "No place called \"%s\". Try the town on its own, as in Montreal.",
  "Aucun lieu nommé « %s ». Essayez la ville seule, par exemple Montréal.")

// Status line and errors from the music source and the network (src/net)
X(CmdFailed, "%s failed: %s", "%s : échec (%s)")
X(CmdControl, "Control %s", "Commande %s")
X(CmdSeek, "Seek", "Déplacement dans le morceau")
X(CmdVolume, "Volume", "Volume")
X(CmdVolumeOf, "Volume %s", "Volume de %s")
X(CmdMuteOf, "Mute %s", "Couper le son de %s")
X(CmdUnmuteOf, "Unmute %s", "Remettre le son de %s")
X(CmdGroup, "Group", "Grouper")
X(CmdPlayHere, "Play here", "Jouer ici")
X(CmdLyricsOffset, "Lyrics offset", "Décalage des paroles")
X(ErrZonesChanged, "the zones changed, try again", "les zones ont changé, réessayez")
X(ErrNoVolume, "this zone has no volume control", "cette zone n’a pas de réglage de volume")
X(ErrHifiNoSeek, "the hi-fi cannot seek", "la chaîne ne sait pas se déplacer dans un morceau")
X(ErrNotConnected, "not connected to the music server", "pas connecté au serveur de musique")
X(ErrNotConnectedYet, "not connected to the music server yet", "pas encore connecté au serveur de musique")
X(ErrNoAnswer, "the music server did not answer", "le serveur de musique n’a pas répondu")
X(ErrRefused, "Roon refused it", "Roon a refusé")
X(ErrRefusedName, "Roon refused it (%s)", "Roon a refusé (%s)")
X(ErrNeedsToken, "the companion needs its access token", "le compagnon demande son jeton d’accès")
X(ErrRoonNotConnected, "Roon is not connected to the companion", "Roon n’est pas connecté au compagnon")
X(StatusNothingPlaying, "Nothing playing in %s", "Rien ne joue dans %s")
X(StatusPlaying, "Playing", "Lecture")
X(StatusPaused, "Paused", "En pause")
X(SleepNotRestored, "Sleep timer: volume not put back", "Minuterie : volume non rétabli")
X(WakeFailed, "Wake-up: %s", "Réveil : %s")
X(WakeRadioInstead, "%s, the radio on %s instead", "%s, la radio sur %s à la place")
X(WakeZoneNotFound, "zone \"%s\" not found", "zone « %s » introuvable")
X(WakeNoZonePlay, "no zone to play", "aucune zone où jouer")
X(WakeRadioNoStart, "the radio did not start, playing what the player had",
  "la radio n’a pas démarré, lecture de ce qu’avait le lecteur")
X(WakeMusicNotFound, "\"%s\" not found, playing what the zone had", "« %s » introuvable, lecture de ce qu’avait la zone")
X(WakeFailZone, "zone not found", "zone introuvable")
X(WakeFailNoAnswer, "the zone did not answer", "la zone n’a pas répondu")
X(WakeFailSilent, "the zone stayed silent", "la zone est restée muette")
X(WakeFailStopped, "the zone stopped", "la zone s’est arrêtée")
X(WifiNotSetUp, "Wi-Fi not set up: join the panel's network to configure it",
  "Wi-Fi non configuré : rejoignez le réseau du panneau pour le configurer")
X(WifiCannotJoin, "Cannot join \"%s\": %s - retrying", "Impossible de rejoindre « %s » : %s - nouvel essai")
X(WifiJoining, "Joining Wi-Fi \"%s\"...", "Connexion au Wi-Fi « %s »…")
X(WifiNotFound, "network not found", "réseau introuvable")
X(WifiWrongPass, "wrong password?", "mot de passe erroné ?")
X(WifiAssocRefused, "association refused", "association refusée")
X(WifiTimeout, "timeout", "délai dépassé")
X(OtherSources, "Other sources: Spotify, AirPlay, TV...", "Autres sources : Spotify, AirPlay, télé…")
X(MusicServer, "Music server", "Serveur de musique")
X(C6Updating, "Updating the Wi-Fi chip to %s - about a minute, do not unplug the panel",
  "Mise à jour de la puce Wi-Fi vers %s - environ une minute, ne débranchez pas le panneau")
X(C6UpdatingPct, "Updating the Wi-Fi chip to %s: %d %% - do not unplug the panel",
  "Mise à jour de la puce Wi-Fi vers %s : %d %% - ne débranchez pas le panneau")
X(NewsNoAnswer, "That feed did not answer (%s). Trying again every %d minutes.",
  "Ce flux n’a pas répondu (%s). Nouvel essai toutes les %d minutes.")
X(NewsNoHeadline,
  "That address answered, but it holds nothing that looks like a headline. An RSS or Atom feed is wanted, "
  "not a web page.",
  "Cette adresse a répondu, mais rien n’y ressemble à un titre. Il faut un flux RSS ou Atom, pas une "
  "page web.")

// The music sources: what they are doing, for the status line
X(CompNeedsToken, "Companion needs its access token (set it in the setup portal)",
  "Le compagnon demande son jeton d’accès (à saisir sur la page d’installation)")
X(CompRoonNotConnected, "Companion: Roon Core not connected", "Compagnon : Roon Core non connecté")
X(CompFailed, "Companion %s failed: %s", "Compagnon, %s : échec (%s)")
X(CompLooking, "Looking for the TextFromTrack companion on the network...",
  "Recherche du compagnon TextFromTrack sur le réseau…")
X(CompNone, "No companion found on the network yet (is it running?)",
  "Aucun compagnon trouvé sur le réseau pour l’instant (est-il lancé ?)")
X(CompNoZone, "The companion sees no Roon zone", "Le compagnon ne voit aucune zone Roon")
X(HeosLooking, "Looking for a HEOS player (Denon, Marantz) on the network...",
  "Recherche d’un lecteur HEOS (Denon, Marantz) sur le réseau…")
X(HeosNone, "No HEOS player found on the network yet (is the hi-fi on?)",
  "Aucun lecteur HEOS trouvé sur le réseau pour l’instant (la chaîne est-elle allumée ?)")
X(HeosRefuses, "The HEOS player at %s refuses the connection", "Le lecteur HEOS en %s refuse la connexion")
X(HeosNoAnswer, "The HEOS player at %s does not answer", "Le lecteur HEOS en %s ne répond pas")
X(HeosNoList, "The HEOS player does not list the players", "Le lecteur HEOS ne donne pas la liste des lecteurs")
X(HeosNoPlayer, "The HEOS player knows no player", "Le lecteur HEOS ne connaît aucun lecteur")
X(HeosNothing, "No HEOS player to follow", "Aucun lecteur HEOS à suivre")
X(RoonLooking, "Looking for the music server on the network...", "Recherche du serveur de musique sur le réseau…")
X(RoonConnecting, "Connecting to %s", "Connexion à %s")
X(RoonFoundNamed, "Found the music server \"%s\". One step left: in its Settings > Extensions, enable \"%s\"",
  "Serveur de musique « %s » trouvé. Dernière étape : dans ses Réglages > Extensions, activez « %s »")
X(RoonFound, "Found the music server. One step left: in its Settings > Extensions, enable \"%s\"",
  "Serveur de musique trouvé. Dernière étape : dans ses Réglages > Extensions, activez « %s »")
X(RoonPaired, "Paired with %s", "Associé à %s")
X(RoonFailed, "Music server: %s", "Serveur de musique : %s")
X(RoonLost, "connection lost", "connexion perdue")
X(RoonNoZone, "The music server has no zone", "Le serveur de musique n’a aucune zone")

// First run: what the automatic choice found (src/net/source_choice.h)
X(AutoCheckingServer, "Found a TextFromTrack companion. Checking for a music server too...",
  "Compagnon TextFromTrack trouvé. Recherche d’un serveur de musique aussi…")
X(AutoLooking, "Looking for your music server, or a TextFromTrack companion, on this Wi-Fi...",
  "Recherche de votre serveur de musique, ou d’un compagnon TextFromTrack, sur ce Wi-Fi…")
X(AutoCompanionAwaiting,
  "Playing through the TextFromTrack companion. To play straight from your music server, enable \"%s\" in "
  "its Settings > Extensions.",
  "Lecture via le compagnon TextFromTrack. Pour passer directement par votre serveur de musique, activez "
  "« %s » dans ses Réglages > Extensions.")
X(AutoCompanion, "Found a TextFromTrack companion: music and lyrics come from it.",
  "Compagnon TextFromTrack trouvé : la musique et les paroles viennent de lui.")
X(AutoServerAwaiting, "Found your music server. One step left: in its Settings > Extensions, enable \"%s\".",
  "Votre serveur de musique est trouvé. Dernière étape : dans ses Réglages > Extensions, activez « %s ».")
X(AutoServerAndCompanion,
  "Found your music server and a TextFromTrack companion: music from the server, lyrics from the companion.",
  "Votre serveur de musique et un compagnon TextFromTrack sont trouvés : la musique vient du serveur, les "
  "paroles du compagnon.")
X(AutoServer, "Found your music server: music comes from it directly.",
  "Votre serveur de musique est trouvé : la musique vient directement de lui.")
X(AutoHeosWhileQuiet,
  "Following another source on the hi-fi (Spotify, AirPlay...) while your music server is quiet. Back to the "
  "server when it plays again.",
  "Suit une autre source sur la chaîne (Spotify, AirPlay…) tant que votre serveur de musique se tait. "
  "Retour au serveur dès qu’il rejoue.")
X(AutoHeos, "Found a HEOS player (Denon, Marantz): following what the hi-fi plays.",
  "Lecteur HEOS (Denon, Marantz) trouvé : le panneau suit ce que joue la chaîne.")

// Lyrics: why there are none (src/net/lyrics_ladder.h)
X(LyricsOff, "Lyrics are turned off for this panel", "Les paroles sont désactivées sur ce panneau")
X(LyricsNoSource,
  "No lyrics source\n\nNo companion is announcing itself on your network, and no fallback lyrics server is "
  "set.\nSet one at http://%s.local",
  "Aucune source de paroles\n\nAucun compagnon ne s’annonce sur votre réseau, et aucun serveur de paroles "
  "de secours n’est défini.\nDéfinissez-en un sur http://%s.local")
X(LyricsTokenRefused, "token refused - check the lyrics token on this panel's page",
  "jeton refusé - vérifiez le jeton des paroles sur la page de ce panneau")
X(LyricsTokenNotAllowed, "token not allowed lyrics - check your account",
  "ce jeton n’a pas droit aux paroles - vérifiez votre compte")
X(LyricsDailyLimit, "daily lyrics limit reached", "limite quotidienne de paroles atteinte")

// Library and queue messages (src/net/library.cpp, queue.cpp)
X(LibLoadFailed, "Could not load the list: %s", "Impossible de charger la liste : %s")
X(LibBackFailed, "Could not go back: %s", "Impossible de revenir en arrière : %s")
X(LibSearchFailed, "Search failed: %s", "La recherche a échoué : %s")
X(LibOpenFailed, "Could not open the library: %s", "Impossible d’ouvrir la bibliothèque : %s")
X(LibResultsFor, "Results for \"%s\"", "Résultats pour « %s »")
X(LibLibrary, "Library", "Bibliothèque")
X(LibNothingFound, "Nothing found", "Aucun résultat")
X(LibEmpty, "Empty", "Vide")
X(LibChanged, "The list changed: reloaded", "La liste a changé : rechargée")
X(LibUseSearch, "Use the Search tab to search", "Utilisez l’onglet Rechercher pour chercher")
X(LibOpenItemFailed, "Could not open \"%s\": %s", "Impossible d’ouvrir « %s » : %s")
X(LibNoCategory, "No %s among the results: choose below", "Aucun « %s » dans les résultats : choisissez ci-dessous")
X(LibSeveral, "Several match \"%s\": choose below", "Plusieurs résultats pour « %s » : choisissez ci-dessous")
X(LibNoExact, "No exact match for \"%s\": choose below", "Rien d’exact pour « %s » : choisissez ci-dessous")
X(LibChooseZone, "Choose a zone first (controls bar)", "Choisissez d’abord une zone (barre de commandes)")
X(LibNoActions, "No actions for \"%s\": %s", "Aucune action pour « %s » : %s")
X(LibNoActionsPlain, "No actions", "Aucune action")
X(LibNoActionOffered, "Roon offers no action for \"%s\"", "Roon ne propose aucune action pour « %s »")
X(QueueLoadFailed, "Could not load the queue: %s", "Impossible de charger la file d’attente : %s")
X(QueuePlaying, "Playing %s", "Lecture de %s")
X(QueuePlayFailed, "Could not play from here: %s", "Impossible de lire à partir d’ici : %s")

// Web pages: what the code builds (src/net/web_update.cpp, portal.cpp)
X(WebTrusted, "This browser is remembered, so no code is needed.",
  "Ce navigateur est mémorisé, aucun code n’est demandé.")
X(WebCodeLabel, "Code shown on this panel's screen", "Code affiché sur l’écran de ce panneau")
X(WebCodePlaceholder, "6 digits", "6 chiffres")
X(WebForgetBrowser, "Forget this browser", "Oublier ce navigateur")
X(WebHeosOption, "The hi-fi itself (a HEOS player: Denon, Marantz)", "La chaîne elle-même (un lecteur HEOS : Denon, Marantz)")
X(WebSrcAuto, "Whatever the panel finds on the network", "Ce que le panneau trouve sur le réseau")
X(WebSrcCompanion, "The TextFromTrack companion", "Le compagnon TextFromTrack")
X(WebSrcDirect, "The music server, directly", "Le serveur de musique, en direct")
X(WebSourceLabel, "Where the music information comes from", "D’où viennent les informations sur la musique")
X(WebBoxElsewhere, "%s plays something else (Spotify, AirPlay…), which the source chosen here does not show.",
  "%s joue autre chose (Spotify, AirPlay…), que la source choisie ici n’affiche pas.")
X(WebBoxFollow, "Follow it: switch to Automatic", "Le suivre : passer en Automatique")
X(WebLnCompanionMode, "In companion mode the companion supplies the lyrics; this setting is used in direct mode.",
  "En mode compagnon, c’est le compagnon qui fournit les paroles ; ce réglage sert en mode direct.")
X(WebLnOff, "Lyrics are turned off.", "Les paroles sont désactivées.")
X(WebLnAsking, "Asking the companion%s (%s)", "Le panneau interroge le compagnon%s (%s)")
X(WebLnOnHost, " on %s", " sur %s")
X(WebLnWithFallback, ", with %s as the fallback", ", avec %s en secours")
X(WebLnOld, ". It is older than 0.7.1, so it answers without your files, corrections or timing offset.",
  ". Il est antérieur à 0.7.1 : il répond sans vos fichiers, vos corrections ni votre décalage.")
X(WebLnNoCompanionFallback,
  "No companion found on your network &mdash; asking %s. A companion that starts here is used first, from the next song.",
  "Aucun compagnon trouvé sur votre réseau &mdash; le panneau interroge %s. Un compagnon qui démarre ici passe "
  "en premier, dès le morceau suivant.")
X(WebLnNone,
  "No companion is announcing itself on your network and no fallback server is set, so this panel has no lyrics "
  "to show. Run the TextFromTrack companion on a computer here, or type the address of an LRCLIB-compatible "
  "server above. The panel looks again every minute.",
  "Aucun compagnon ne s’annonce sur votre réseau et aucun serveur de secours n’est défini : ce panneau n’a "
  "donc pas de paroles à afficher. Lancez le compagnon TextFromTrack sur un ordinateur de la maison, ou "
  "saisissez plus haut l’adresse d’un serveur compatible LRCLIB. Le panneau regarde de nouveau chaque minute.")
X(WebLnLooks, "This panel looks for a companion on your network when a track starts.",
  "Ce panneau cherche un compagnon sur votre réseau au début de chaque morceau.")
X(WebLnLooksFallback, "This panel looks for a companion on your network when a track starts, and asks %s when there is none.",
  "Ce panneau cherche un compagnon sur votre réseau au début de chaque morceau, et interroge %s quand il "
  "n’y en a pas.")
X(WebShowing, "Showing %s", "Affiché : %s")
X(WebWakeRadio,
  "Wake-up radio <small>(an internet radio address, played on a HEOS player at the wake-up, or when your music "
  "server's zone stays silent; empty = none)</small>",
  "Radio du réveil <small>(adresse d’une radio internet, jouée sur un lecteur HEOS au réveil, ou quand la "
  "zone de votre serveur de musique reste muette ; vide = aucune)</small>")
X(WebHifiIntro,
  "Hi-fi power: the player that switches each zone's system (and the amplifier wired to it) on and off - with "
  "the sleep timer, the wake-up and the power button in the zone list.",
  "Alimentation de la chaîne : le lecteur qui allume et éteint le système de chaque zone (et l’ampli qui "
  "y est relié) - avec la minuterie, le réveil et le bouton marche/arrêt de la liste des zones.")
X(WebHifiAuto, "Automatic: %s", "Automatique : %s")
X(WebNoneLower, "none", "aucun")
X(WebNone, "None", "Aucun")
X(WebWrongCode,
  "That code is wrong or has expired. Nothing was saved. The panel's screen shows a new code; what you typed "
  "is still here.",
  "Ce code est faux ou a expiré. Rien n’a été enregistré. L’écran du panneau affiche un nouveau code ; ce "
  "que vous avez saisi est toujours là.")
X(WebBadCompanion, "Nothing was saved. The companion address starts with http://",
  "Rien n’a été enregistré. L’adresse du compagnon commence par http://")
X(WebBadLyrics, "Nothing was saved. The lyrics server starts with http:// or https://, or is the word none.",
  "Rien n’a été enregistré. Le serveur de paroles commence par http:// ou https://, ou est le mot none.")
X(WebBadNews, "Nothing was saved. The news feed starts with http:// or https://",
  "Rien n’a été enregistré. Le flux d’actualités commence par http:// ou https://")
X(WebBadRadio, "Nothing was saved. The wake-up radio starts with http:// or https://",
  "Rien n’a été enregistré. La radio du réveil commence par http:// ou https://")
X(WebChSource, "music source", "source de la musique")
X(WebChCompanion, "companion address", "adresse du compagnon")
X(WebChToken, "companion token", "jeton du compagnon")
X(WebChLyrics, "lyrics", "paroles")
X(WebChLyricsToken, "lyrics token", "jeton des paroles")
X(WebChWeather, "weather town", "ville de la météo")
X(WebChNews, "news feed", "flux d’actualités")
X(WebChRadio, "wake-up radio", "radio du réveil")
X(WebChHifi, "hi-fi", "chaîne")
X(WebSaved, "Saved", "Enregistré")
X(WebRestartsSource, "The panel restarts to use its new source.", "Le panneau redémarre pour utiliser sa nouvelle source.")
X(WebSavedList, "Saved: %s.", "Enregistré : %s.")
X(WebNothingToChange, "Nothing to change; all the fields already said that.",
  "Rien à changer ; tous les champs disaient déjà cela.")
X(WebNotForgotten, "Nothing was forgotten: this browser was not remembered.",
  "Rien n’a été oublié : ce navigateur n’était pas mémorisé.")
X(WebForgotten, "Forgotten. The next change asks for the code on the panel's screen.",
  "Oublié. La prochaine modification demandera le code affiché sur l’écran du panneau.")
X(WebUpWrongCode, "Wrong or expired code: open this page again to get a new one on the panel.",
  "Code faux ou expiré : rouvrez cette page pour en obtenir un nouveau sur le panneau.")
X(WebUpNoMemory, "Not enough memory to receive the firmware.", "Pas assez de mémoire pour recevoir le logiciel.")
X(WebUpCannotStart, "Cannot start the update: %s", "Impossible de lancer la mise à jour : %s")
X(WebUpTooLarge, "File too large for a firmware slot.", "Fichier trop gros pour un emplacement de logiciel.")
X(WebUpWriteFailed, "Write failed: %s", "L’écriture a échoué : %s")
X(WebUpShaMismatch, "Checksum does not match: nothing installed. The panel received sha256 %s, you asked for %s.",
  "La somme de contrôle ne correspond pas : rien n’a été installé. Le panneau a reçu le sha256 %s, vous "
  "avez demandé %s.")
X(WebUpShaScreen, "That file is not the one you asked for: nothing installed.",
  "Ce fichier n’est pas celui demandé : rien n’a été installé.")
X(WebUpInvalid, "Not a valid firmware image: %s", "Ce n’est pas une image de logiciel valide : %s")
X(WebUpInterrupted, "Upload interrupted, nothing installed.", "Envoi interrompu, rien n’a été installé.")
X(WebUpInstalled,
  "Installed (sha256 %s). The panel restarts now; it goes back to the previous version by itself if this one "
  "does not start properly.",
  "Installé (sha256 %s). Le panneau redémarre maintenant ; il revient tout seul à la version précédente si "
  "celle-ci ne démarre pas correctement.")
X(WebUpNone, "No firmware received.", "Aucun logiciel reçu.")

// Setup portal (the panel's own Wi-Fi, before it has a network)
X(PtTitle, "TFT Panel setup", "Installation de TFT Panel")
X(PtLooking, "Looking for networks&hellip; <a href=/>refresh</a>", "Recherche des réseaux&hellip; <a href=/>actualiser</a>")
X(PtTap, "Tap your network <small>(2.4 GHz only)</small>", "Touchez votre réseau <small>(2,4 GHz seulement)</small>")
X(PtNotListed, "Not in the list? Type its name below, or <a href=/>refresh</a>.",
  "Absent de la liste ? Saisissez son nom ci-dessous, ou <a href=/>actualisez</a>.")
X(PtNetwork, "Wi-Fi network", "Réseau Wi-Fi")
X(PtPassword, "Wi-Fi password", "Mot de passe Wi-Fi")
X(PtUnchanged, "unchanged if left empty", "inchangé si laissé vide")
X(PtSetUnchanged, "set — unchanged if left empty", "défini — inchangé si laissé vide")
X(PtCompanion, "Companion address <small>(optional, found automatically on the LAN)</small>",
  "Adresse du compagnon <small>(facultatif, trouvé tout seul sur le réseau local)</small>")
X(PtToken, "Companion access token <small>(only if the companion has ACCESS_TOKEN)</small>",
  "Jeton d’accès du compagnon <small>(seulement si le compagnon a un ACCESS_TOKEN)</small>")
X(PtLyrics,
  "Fallback lyrics server <small>(direct only; a companion found on the network always comes first; this is "
  "asked when there is none. <code>none</code> = no lyrics)</small>",
  "Serveur de paroles de secours <small>(direct seulement ; un compagnon trouvé sur le réseau passe toujours "
  "en premier ; celui-ci sert quand il n’y en a pas. <code>none</code> = pas de paroles)</small>")
X(PtLyricsToken, "Lyrics server token <small>(only if it asks for one)</small>",
  "Jeton du serveur de paroles <small>(seulement s’il en demande un)</small>")
X(PtLyricsTft,
  "<b>Lyrics from TextFromTrack</b> <small>(free, no account: 250 songs a day. The panel then sends the songs it "
  "looks up to TextFromTrack. Want more? Your own account’s token in the field above.)</small>",
  "<b>Paroles de TextFromTrack</b> <small>(gratuit, sans compte : 250 morceaux par jour. Le panel envoie alors les "
  "morceaux qu’il cherche à TextFromTrack. Besoin de plus ? Le jeton de votre propre compte, dans le champ "
  "ci-dessus.)</small>")
X(PtSave, "Save and restart", "Enregistrer et redémarrer")
X(PtBadName, "The network name must be 1 to 32 characters.", "Le nom du réseau fait de 1 à 32 caractères.")
X(PtBadPass, "A WPA password is 8 to 63 characters (leave it empty for an open network).",
  "Un mot de passe WPA fait de 8 à 63 caractères (laissez-le vide pour un réseau ouvert).")
X(PtBadCompanion, "The companion address starts with http:// (for example http://192.168.1.20:3888).",
  "L’adresse du compagnon commence par http:// (par exemple http://192.168.1.20:3888).")
X(PtBadLyrics, "The lyrics server starts with http:// or https://, or is the word none.",
  "Le serveur de paroles commence par http:// ou https://, ou est le mot none.")
X(PtSaved, "The panel restarts and joins <b>%s</b>. Reconnect this phone to your usual Wi-Fi.",
  "Le panneau redémarre et rejoint <b>%s</b>. Reconnectez ce téléphone à votre Wi-Fi habituel.")

// Web pages: template text (`%Id%` in SETTINGS_PAGE and PAGE). HTML is allowed. PgUpPick to
// PgUpNotSha sit inside JavaScript quotes: no ASCII ' there.
P(PgLang, "en", "fr")
P(PgCompanionAddr, "Companion address <small>(empty = found on the network)</small>",
  "Adresse du compagnon <small>(vide = trouvé sur le réseau)</small>")
P(PgCompanionToken, "Companion access token <small>(only if it has one; empty leaves it unchanged)</small>",
  "Jeton d’accès du compagnon <small>(seulement s’il en a un ; vide = inchangé)</small>")
P(PgLyricsServer,
  "Fallback lyrics server <small>(a companion found on the network always comes first; this LRCLIB-compatible "
  "address is asked when there is none. <code>none</code> = no lyrics)</small>",
  "Serveur de paroles de secours <small>(un compagnon trouvé sur le réseau passe toujours en premier ; cette "
  "adresse compatible LRCLIB sert quand il n’y en a pas. <code>none</code> = pas de paroles)</small>")
P(PgLyricsToken, "Lyrics server token <small>(only if it asks for one)</small>",
  "Jeton du serveur de paroles <small>(seulement s’il en demande un)</small>")
P(PgLyricsTft,
  "<b>Lyrics from TextFromTrack</b> <small>(free, no account: 250 songs a day. The panel then sends the songs it "
  "looks up to TextFromTrack. Want more? Your own account’s token in the field above.)</small>",
  "<b>Paroles de TextFromTrack</b> <small>(gratuit, sans compte : 250 morceaux par jour. Le panel envoie alors les "
  "morceaux qu’il cherche à TextFromTrack. Besoin de plus ? Le jeton de votre propre compte, dans le champ "
  "ci-dessus.)</small>")
P(PgWeather,
  "Weather town <small>(add a region or country if the name is shared: <code>Montreal, Canada</code>, "
  "<code>Paris, Texas</code>, <code>Lyon, France</code>)</small>",
  "Ville pour la météo <small>(ajoutez une région ou un pays si le nom est partagé : <code>Montreal, Canada</code>, "
  "<code>Paris, Texas</code>, <code>Lyon, France</code>)</small>")
P(PgNews, "News feed <small>(RSS or Atom, slid under the clock; empty = none)</small>",
  "Flux d’actualités <small>(RSS ou Atom, qui défile sous l’horloge ; vide = aucun)</small>")
P(PgSave, "Save", "Enregistrer")
P(PgFooter, "Firmware update: <a href=/update>/update</a> &middot; open source (MIT):",
  "Mise à jour du logiciel : <a href=/update>/update</a> &middot; code ouvert (MIT) :")
P(PgUpTitle, "%NAME% update", "Mise à jour de %NAME%")
P(PgUpHeading, "Update %NAME%", "Mettre à jour %NAME%")
P(PgUpRunning,
  "Running <b>%VERSION%</b>. Choose a firmware file (<code>tft-panel-vX.Y.Z.bin</code>) and type the code shown on "
  "the panel's screen.",
  "Version en cours : <b>%VERSION%</b>. Choisissez un fichier de logiciel (<code>tft-panel-vX.Y.Z.bin</code>) et "
  "saisissez le code affiché sur l’écran du panneau.")
P(PgUpCode, "6-digit code", "Code à 6 chiffres")
P(PgUpSha, "sha256 from the release (optional)", "sha256 de la version (facultatif)")
P(PgUpShaNote,
  "Paste the line from <code>%ASSET%-vX.Y.Z.sha256</code> and the panel refuses the file if it does not match. "
  "The panel checks the image itself either way, and goes back to this version if the new one does not start.",
  "Collez la ligne de <code>%ASSET%-vX.Y.Z.sha256</code> et le panneau refuse le fichier s’il ne correspond pas. "
  "Le panneau vérifie l’image dans tous les cas, et revient à cette version si la nouvelle ne démarre pas.")
P(PgUpGo, "Upload and install", "Envoyer et installer")
P(PgUpReleases, "The firmware files and their sha256 are on the releases page,",
  "Les fichiers du logiciel et leur sha256 sont sur la page des versions,")
P(PgUpAsset,
  "This panel takes <code>%ASSET%-vX.Y.Z.bin</code> &mdash; the name matters: two different screens can share "
  "the same chip.",
  "Ce panneau prend <code>%ASSET%-vX.Y.Z.bin</code> &mdash; le nom compte : deux écrans différents peuvent "
  "avoir la même puce.")
P(PgUpPick, "Pick a file and type the code.", "Choisissez un fichier et saisissez le code.")
P(PgUpUploading, "Uploading # %", "Envoi # %")
P(PgUpLost, "Upload failed (connection lost).", "L’envoi a échoué (connexion perdue).")
P(PgUpNotSha, "That does not look like a sha256: 64 hex characters.",
  "Ce n’est pas un sha256 : 64 caractères hexadécimaux.")
