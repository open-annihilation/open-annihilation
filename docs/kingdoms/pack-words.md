# Kingdoms texts without an id

Kingdoms' own tables have no id for the texts below: the original kept the
War Room's in its program, and the messages about a network game are Open
Annihilation's. A language pack words each one in its `text.tdf`, with the
English below as the id:

```
[Unable to find user: {player}.]
{
  Russian=Игрок {player} не найден.;
}
```

- A word in braces, such as `{player}`, stands for a name or a number. Put
  it where the sentence needs it.
- A text of several lines has an id for each line.
- A line that the War Room shows in square brackets has its id without them.
- The login console breaks its lines after 30 characters. The hints on the
  map of Darien keep each line whole, so put a sentence across the lines as
  it fits. A line can be a single space.
- A text left out stays English. The game's own five languages show these
  texts in English, as they always did.

The names of the territories, and their descriptions, are ids too, as the
installation's definition of Darien writes them. What the Boneyards service
sends is shown as it comes: the news, the gatherings and what players write.

## Entering

```
Checking for updates...
boneyards.hpi: begin verify (file size: 460225)
boneyards2.hpi: begin verify (file size: 48535)
Jersey.hpi: begin verify (file size: 67469)
V2Rocket.hpi: begin verify (file size: 486289)
V3Rocket.hpi: begin verify (file size: 2735599)
meta.hpi: begin verify (file size: 2105720)
Update sequence complete
Welcome to the Boneyards.
Enter your username and
password, or press the
Register button at the
upper right corner to
register.
If this is your first time
here, press the Register
button at the upper right
corner to register.
Searching for a Server
Server System Found...
Requesting Permission
Permission Granted
PERMISSION DENIED
If you are a registered user, check Username and/or Password for errors.
Otherwise, press the register button to register.
No guests. Register makes an account.
Type your username and password
Signing in...
Contacting Central Command
Contact Established
Verifying Clearance
Transimision aborted by request.
Server Not responding
Try a different server or come back later
Unable to access dossier, Login Aborted
Unable to login to Boneyards, try again later.
The username provided was invalid (letters, numbers, and the underscore are acceptable).
Another player is already using that (guest) username, choose another.
The password you provided was not correct for the username.  Check the values and try again.
The password you provided was not correct for the username.  Check the values and try again. Forgot it? Reset it at coreprime.net/forgot
Someone is already logged in as that (registered) username.
The registered username provided was not found.
Guest logins are currently disabled.
Please choose another username and try again.
Open this page in your browser
Register here for the
Boneyards. If you've already
registered for TA97 you
may register with the same
username and password.
Submitting Registration Request
ENLIST ON THE WEB
Scan the code, or open
the address in a browser
Then log in here
with your new name
NO CD KEY NEEDED
No proof of ownership is asked
SCAN TO REGISTER
One address serves every Core Prime server.
IN-GAME FORM
Back to login
Your password travels as a digest, never in clear.
Ready to enlist.
Enter a name.
The passwords do not match.
A password cannot contain an apostrophe.
Enter a password.
Enter an e-mail address.
This server does not take
registrations from the game yet.
Please use the web page.
That name is taken.
Please choose another.
The War Room could not be loaded.
The War Room could not be attached. Close other programs and try again.
The War Room could not be started. Close other programs and try again.
An unexpected network
disconnect has occurred.
Unable to connect to
login server.
Boneyards server.
Please try again later.
```

## Talk, people and gatherings

```
<Welcome to the TA Kingdoms Boneyards OPEN BETA. Use the help in the lower right hand corner of the screen if you get stuck.>
<Welcome to the Darien Crusades.>
War Room
War Room: {gathering}
<Entered Gathering: {gathering}>
<Couldn't re-enter gathering. Chat temporarily disabled>
<Game: {text}>
<Whispered>
<You whispered to {player}> {text}
<You paged user {player}> {text}
<Reply to Page>
<Sorting people list by Name>
<Sorting people list by Rank>
<Sorting people list by Time on>
No Battles
{count} Battle
{count} Battles
View Profile
Whisper Lock
Whisper UnLock
Mute User
Un-Mute User
Invite into House
View Gathering
Enter Gathering
Hide Gathering
Failed to enter Gathering.
Returning to Previous Gathering.
Returning to default gathering.
The Boneyards is too busy right now.
Please try again, later.
Going to another server is not in this build.
The gathering could not be created.
Persistent
Debriefing
User Created
Invalid
Required
The epic battle of honor and terror, the Darien Crusades, is now ready for action. Come and get it!
Houses (Coming Soon)
Quick Play (Coming Soon)
Map of Darien
Crusades War Room
Entered '{gathering}'
Entry to '{gathering}' failed
Entry to '{gathering}' failed - Attempting a Default
Entry to '{gathering}' failed - The frequency no longer exists
Unable to enter chat on this planet. Please try another.
Unable to Create New Frequency
Whisper Lock Deactivated
Whisper Lock on '{player}' Activated
Whisper failed - Message Not Sent
```

The strip over both war rooms shows tips that the game reads from the installed program. Each tip is
its own id, as the strip shows it in English.

## Typed commands

```
<<<< Command Summary >>>>>
Show this list:
Whisper msg to user:
Lock whisper on user:
Clear whisper lock:
Page msg to user:
Muzzle user:
Stop muzzling user:
Locate user:
Create frequency:
Create private frequency:
Go to frequency:
Usage:
User name too long
Room name too long
Room password too long
Room description too long
Room creation failed
User '{player}' not found in this chat room.
Frequency '{gathering}' not found in this chat area.
Frequency '{gathering}' requires password.
Already in frequency '{gathering}'
Already trying to go to frequency '{gathering}'
Only registered users have access to this feature.
Visit the Registration console to register.
{player} is not currently logged in.
{player} is currently chatting on Planet {area} Frequency {gathering}.
{player} is currently examining battles on Planet {area}.
{player} is currently engaged in Battle {game} on Planet {area}.
{player} is currently on Server {server}.
{player} does not exist.  Check spelling and try again.
{player} is currently viewing the Map, News, Help, Ladders, or Recon.
There has been a locator system error.  Please try again later.
```

## The locator

```
Press locator button located directly below to search for users or games.
Right click for quick access.
Unable to find user: {player}.
Unable to find game: {game}.
This person is chatting.
This person is in the Darien Crusades.
This person is in the Darien Crusades and is engaged in battle.
This person is engaged in battle.
This person is logged in on another server:
This person is reading news or help.
This person does not exist.
This person could not be found.
This is a Darien Crusades battle.
Area: {area}
Gathering: {gathering}
Go to
Go to Server
Page
Page Person
Find Battle
View Battle
Join Battle
Darien Crusades
```

## Battles and Quick Play

```
For Fun
Duel
Winner Takes All
Clash of Nations
Crusades Units Testing
Revised Balance
Creon Game
Unknown
Game Ends
Game Continues
DeathMatch
Game Time: Not Available
{count} Minutes
You must enter a game name
The game formerly known as '{game}' went away
User already in game
Wrong password for game
Game is full
You can not join this battle. Terror vs. Terror and Honor vs. Honor battles are not allowed.
You can not join this game. It already contains too many crusaders of your allegiance.
INTERNAL:  the player is not the correct type to start/join the requested type of game in that battle area
INTERNAL:  bad area id or user in incorrect area
INTERNAL:  failed to create the game info structure or add it to the gaem dictionary
INTERNAL:  some options specified by the user did not match the requested game type
INTERNAL:  Unknown failure
Side
Favourite map
Any side
Any map
Stop searching
Searching for game.
Searching for game..
Searching for game...
Average wait: Unknown
QuickPlay is not open for this account.
That battle is not allowed on this planet.
You are already in a battle.
That battle has filled.
That battle was abandoned.
The queue dropped this search.
Those settings cannot be queued.
The search could not be started.
```

## Houses

```
Overview
Achievements
Page Member
Set Champion
Boot Member
Pledge Fealty
Set Leader
Reject User
Leave House
Boot User: {player}?
Make {player} the house champion?
Make {player} the leader of your house? You stay in it as a member.
Reject {player} from your house?
Reject everyone who waits for your house?
Invite {player} into your House?
You will be notified when {player} accepts/rejects your invitation.
Leave the house {house}?
Its champion becomes its leader.
The member who joined first becomes its leader.
You are its only member, so the house is disbanded.
You have been invited to join the house {house}.
Creating a house of your own ends the invitation.
{player} has been awarded the honor of House Champion.
Your answer:
Join the House
Decline
Answer Later
Your house membership is pending. You may create your own house. Doing so will cancel your pending membership.
Your house membership is pending. You must achieving the 4th rank before you can create your own house.
You must be invited by a house member to join a house. You may create your own house.
You must be invited by a house member to join a house. You must achieving the 4th rank before you can create a house.
Unable to join this house at this time. The invitation may have ended.
Unable to decline this invitation at this time. It may have ended.
Unable to leave the house at this time. Please try again later.
Unable to set house leader at this time. Please try again later.
Unable to set house champion at this time. Please try again later.
Unable to reject this user from your house at this time. Please try again later.
Unable to pledge fealty at this time. Please try again later.
Unable to boot user at this time. Don't worry - you can still boot him out later.
Unable to nominate this user at this time. Please try again later.
Unable to set House Member data. Please try again later.
The crest you have selected is alrealdy reserved. Please select a different one.
The house name you have entered is already reserved, please select a different one.
Both your house name and crest are already taken. Please select a different name and crest.
House could not be created. Please try again later.
Could not find a valid default house
Warning: House info could not be set. Please try to set this information again later.
Paging a house is not in this build.
Paging a member is not in this build.
```

## Profiles, news, ladders and help

```
User “{player}” is not listed in this ladder.
{player}'s Profile
Your Profile
Edit Profile
Affiliation changed successfully.
Affiliation could not be changed.
Profile updated successfully.
Profile could not be updated.
Registration updated successfully.
Registration could not be updated.
Try again later.
Changing affiliations will cost you a rank. Press Ok to continue.
You are currently a member of a house. You may not change your affiliation while you are a house member. To resign from your house press ok.
You are about to leave your House. Press Ok to confirm.
Congrats, you got this far. But, sorry this part isn't done yet. Don't feel bad, go talk to Jeff - He'll buy you some coffee
Search
Search News
Search Ladders
News Article
Player Name
Help Keyword
Waiting for contents list to load.
Waiting for contents list to load from Internet.
The contents list could not be loaded.
The page could not be loaded.
For details on a house, select it from the list.
Use the filter button to narrow down your search.
You must enter a ladder name
Could not find keyword: {word}
```

## The Darien Crusades

```
Checking Crusade Status...
The Darien Crusades has
begun anew since your last
visit. Click this button to
see what you missed.
This is a contested territory. This is the
only place where battles may be fought.
Your victories and defeats will count for
control of this land. Right click on the
territory to battle here. The ~ key will
cycle through additional information
about the territories.
This is an uncontested territory. You may
not fight here this day. Green and blue
territories are controlled by the Order of
Honor. Brown and beige lands are
controlled by the Council of Terror.
This gives additional information about the contested
territory you have selected. The scale at the bottom
measures how close the territory is from being
captured by Honor (green) or Terror (brown).
The Crusades service is not available in this build.
Land
Coastal
Enter Territory
Details
Go to Battles
Territory Details
Honor
Terror
Contested
Order of Honor
Council of Terror
On
Off
{side} has momentum ( {lead} / {all} )
{days}d {hours}h {minutes}m Contested
{days} days {hours} hours and {minutes} minutes
{territory} is now controlled by {side}. {holder} owns top honors in this land.
The War is Over - Honor is Victorious.
The War is Over - Terror is Victorious.
Could not login to the Darien Crusades. Please try back later
Could not logout of metagame. Please try again later
Warning: While attempting to login to metagame, you were already logged in
Peace
Not Today
Not in Darien
Darien
Darien is at War
The Battle Lines are Drawn
Sir, News from the East...
The Dead Walk
My Lord, they are Coming
They are Here
The end will come...
Choose your side wisely
Welcome to the
Silence
The War is Over
The Order of Honor
Lies in Ruins!
The Council of Terror
Reigns Supreme
Has been Crushed!
Downloading {file}...
No replay is available for this war.
HTTP Error: Please try again later
```

## The options of the picture

```
Desktop
Custom
```

## Before the menu and in network games

```
Free internet play on the boneyards. Think you're pretty good? Prove it.
A game is already open.
Could not advertise the Kingdoms game.
Could not ask the host for the map.
Could not close the Kingdoms game to new players.
Could not confirm the guest's settings.
Could not join the Kingdoms game.
Could not open the network connection.
Could not register the local player.
Could not resolve the local or host address.
Could not search for Kingdoms games.
Could not send the changed setting.
Could not send the chat line.
Could not send the guest's game file check.
Could not send the guest's settings.
Could not send the mission settings.
Could not send the player's settings.
Could not send the selected colour.
Could not send the selected map.
Could not send the selected side.
Could not send the selected team.
Could not send the unit limit.
Could not send this machine's unit data.
Could not tell the players who was put out of the room.
Failed to exchange the selected unit names.
Failed to exchange the unit data.
Invalid network unit name.
Invalid team selection.
Missing starting commander.
No unit catalogue for this mission.
Only the host can change the settings before play.
Only the host can select the map before play.
Only the host can set the unit limit before play.
Only the seated guest can change readiness.
The battle room was not kept.
The game password is longer than 15 characters.
The host could not start the launched battle.
The host did not send the map.
The host plays the original game, which cannot play with a mod profile.
The host put this player out of the battle room.
The host started before its mod, profile and mutators arrived.
The host's mutator list did not arrive whole.
The last loading records could not be sent.
The launch's map name is too long for a room.
The launch's names are too long for a room.
The launch's password is too long for a room.
The launch's rules came after the room was opened.
The network match did not finish loading.
The network mission is not selected.
The other Kingdoms player did not start loading.
The other player plays the original game, which cannot play with a mod profile.
The other player plays the original game, which cannot play with mutators.
The peer's commander could not be placed.
The player's name is longer than 12 characters.
The players selected different unit files.
The recording will be named after the date, time and map.
The recording will be named {name}.
The room has no such setting.
The selected map is not available in this room.
There is no chat line to send.
There is no other player in the battle room.
This game is being recorded as {name}.
This game is not being recorded.
The recording is incomplete.
This installation has no online battle room.
This machine's mod, profile or mutators could not be sent.
Timed out waiting for the host's map.
Timed out waiting for the other Kingdoms player.
Timed out waiting for the other player's unit data.
Timed out waiting for the peer's unit catalogue.
```
