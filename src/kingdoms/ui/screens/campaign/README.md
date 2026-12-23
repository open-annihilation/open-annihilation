# Kingdoms campaign, briefing and loading screens

Target `oa-kingdoms-ui-screens-campaign`, header `oa/kingdoms/ui/screens_campaign.hpp`, namespace `oa::kingdoms::ui::screens_campaign`.

Play the Adventure opens the chooser over the Book of Darien. Type a name
or select a player and choose a campaign. The Iron Plague stays visible
but unavailable without its tables and first mission. The lists keep their
sliders, including the draggable thumb. Profile changes last for this visit.
Browsing the book and its player list leaves the installation and saved games untouched.

The chooser reads FavoriteUser and FavoriteCampaign from GameOptions.
The book limits arrow clicks to earned chapters. Left and Right preview
locked chapters with Play disabled. A new player
starts on chapter one with both arrows disabled. Typing wasabi in the
book unlocks the installed chapters. Change player, open the saved games
dialog or play a chapter movie.

The book uses `fill_loading` to show the first map stage. As the match loads,
the shared loading dialog updates the captions, progress bars and movie.
The last picture and controls stay in place until play begins, even when
the player opens and closes the briefing.

F2 from loading previews the paused briefing. F2 again opens the scrolling
Game Information page. Choose Briefing to reopen the page. Escape closes
one dialog at a time. The game desktop can use `fill_briefing` with the
current game's pause state, mission kind, chapter, localized headings and
orders, then `dismiss_briefing` on close. The Game Information owner supplies
its parent and the briefing page to `fill_game_info` for placement in the guide.
The scrolling list keeps the latest 65,535 orders. Its slider is a
separate control and does not count toward the row limit.

Play opens the side's movie, which the application names (`side_film`), then
the chapter's own. A missing one is passed over and a skip leaves out both.
The application loads the selected mission when they end
or the player skips them. Press Enter to begin playing or Escape to return.
A victory advances the active book for this player during the session.
Load Game opens the player's saved battles from the book or pause menu.
Resuming a battle returns the journal to its saved chapter without unlocking later pages.
A recording player will need to supply the recorded
names and completed percentages, including the eighth row. The Atlas is
an external HTML document with no menu controls.

The `kingdoms-ui-screens-campaign` tests cover the installed controls,
saved chapters, both briefing layouts, campaign availability and session
filtering. The application tests exercise Play the Adventure and check the
pictures before dismissal, including movie playback and loading.
