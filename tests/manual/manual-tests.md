# Manual tests - EVE Dashboard

The one script for checks by hand: whatever needs a real screen, EVE itself or patience. What a program can check is
in the `*_tests.blood` files, which `blood\build.ps1` runs.

It follows the app from the first start onwards. Each section can be done on its own.

**Keep it true:** a change that adds, alters or removes something checked here updates this file in the same change.
No second file, and no step for something that is gone.

**Setup for all.** Your own PC with EVE's gamelogs, and an `EVEDashboard.exe`: from the releases page, or made with
`blood\build.ps1`, which puts it in `blood\.build\`. If EVE Dashboard is already running, right-click its icon beside
the clock (or behind the **^** arrow there) and choose **Quit**.

**Your data** is in `%APPDATA%\EveDashboard\`, and that is the folder the app uses. Before the steps that delete,
combine or break something (sections 1, 5, 6, 9, 10 and 11), quit the app and copy that folder somewhere safe.

**Cleanup for all.** Quit from the icon. If you made a copy, delete `%APPDATA%\EveDashboard\` and put the copy in its
place. What you mined since is added again from the gamelogs. If you switched on **Start with Windows** only for the
test, switch it off first.

---

## 1. First start

**Setup.** For step 1, a Windows 11 with nothing extra installed: Windows Sandbox, a new virtual machine, or a PC
without developer tools. For the rest, your copy is made and `%APPDATA%\EveDashboard\` is renamed out of the way.

1. On the clean PC, double-click `EVEDashboard.exe`. If Windows warns about an unknown publisher, choose **More
   info**, then **Run anyway**.
   - Expected: the window opens. No message about a missing DLL, and no black console window, not even for a moment.
     It says **No game logs found**, and a button lets you choose the folder.
2. On your own PC, start the exe.
   - Expected: the window opens within two seconds. A bar shows how far it is with reading what you mined before.
3. While it catches up, open **Settings** and go back to **Live**.
   - Expected: both answer at once.
4. Wait for the end.
   - Expected: a bar says how many sessions were added. **See them** opens the list. **Live** shows your pilots
     with when each was last seen, and your last session with its ISK.

## 2. Live

**Setup.** Mine with two or more pilots, for an hour if you can.

1. Start mining.
   - Expected: within a second of the first ore **Live** shows **Mining** with a running clock, without you
     starting anything.
2. Compare a pilot's m3 with what EVE's own mining ledger says for the same time.
   - Expected: the same units of each ore, apart from what was mined before the app's session began.
3. Look at the chart, the line beside each pilot, and **Refined at**.
   - Expected: all move along by themselves. A pilot who stops gets an **Idle** time in **Last ore**.
4. Stop with every pilot and wait the pause minutes (5 unless you changed them).
   - Expected: one sound, and **Paused**. The clock and ISK per hour stand still.
5. Mine again.
   - Expected: the other sound, and **Mining**. The chart has a gap that says how long the pause was.
6. Click **Columns** above the pilots. Untick one, tick another, and move one up. Close it.
   - Expected: the table follows at once, the same for every pilot. After a restart it is still so.
7. Make the window as wide as your screen.
   - Expected: each pilot's numbers stand right beside the name. The empty space is at the right of everything.
8. In the line above the pilots, drag the small upright line after the names, then the one after **ISK/h**.
   - Expected: that column gets wider or narrower under the mouse, for every pilot, and the others keep their width.
     After a restart it is still so. **Columns** has a **Reset** that brings the usual widths back.
9. Drag the window to less than half its width, then wide again.
   - Expected: it becomes one column with nothing cut off, and back. No flicker or left-over pieces.
10. Click **Start fresh** and confirm.
   - Expected: **Ready when you are**. The session so far is in **Sessions**. The next ore starts a new one.

## 3. Settings

1. Change **Theme** and **Text size** and look at **Live** and **Settings** in each.
   - Expected: everything can be read, nothing is cut off.
2. Switch between **Buy orders**, **Sell orders** and **Split**.
   - Expected: the ISK on **Live** changes within a second.
3. Type `72.5` in **Refining yield**, wait a second and look at **Live**.
   - Expected: **Refined at 72.5%** with fewer units and ISK. `99` gets a coloured edge and changes nothing.
4. Type `1` in **Pause after**, wait, then type `99`.
   - Expected: `1` counts. `99` gets a coloured edge and says which numbers are allowed.
5. Drag the volume, let go, and switch **Play a sound** off and on.
   - Expected: you hear the sound at the volume where you let go.
6. Click the station. Choose Amarr with **GoonMetrics** as the source.
   - Expected: a line says that GoonMetrics gave no prices for Amarr and that ESI may have them. With **ESI** the
     line goes after some seconds.
7. Add a station: first with `abc` as its ID, then with `60012667`, a name and a system. Remove it again.
   - Expected: the first try says what is wrong. The second adds it. The four trade hubs have no **Remove**.
8. Click **Change** beside the log folder and choose an empty folder. Choose the right one again.
   - Expected: **No game logs found**, then your pilots again.
9. Click **Check it** beside **My data**.
   - Expected: **Everything is fine** and the number of sessions.
10. Click **Licences**, then **Back to settings**.

## 4. Beside the clock

1. Close the window for the first time.
   - Expected: Windows shows one note that the app is still recording. The icon stays. It never shows that note again.
2. Point at the icon.
   - Expected: `EVE Dashboard - ` and `Mining` with your ISK per hour, `Paused`, or `Watching` with your number of pilots.
3. Click the icon.
   - Expected: the window is exactly where it was, at the same size.
4. Right-click the icon.
   - Expected: a menu with **Open EVE Dashboard** and **Quit**. Clicking elsewhere closes it. **Quit** ends the app
     and the icon goes.
5. Start the exe a second time while it runs, once with its window behind another one, once with only the icon.
   - Expected: no second copy. Both times the window of the first one comes to the front.
6. Close the window halfway through a mining session, and stop and start mining.
   - Expected: the sounds still come. Nothing is missing in the session when you open the window again.
7. Quit while the pilots go on mining. Start the app a few minutes later.
   - Expected: what was mined meanwhile is there, in the same session.
8. In **Settings** switch **Keep running when I close the window** off, and close the window.
   - Expected: the app ends and the icon goes.
9. Switch **Start with Windows** on and restart Windows.
   - Expected: only the icon appears, no window. Switch it off again and restart: no icon.
10. Leave the app running with only its icon overnight, with the PC asleep for part of it. Mine a little the next day.
    - Expected: a new session for the new EVE day (UTC). In Task Manager, **Details**, the app uses less than 50 MB.
11. Restart Windows while the app is running. Start the app again.
    - Expected: Windows does not complain about the app, and the app does not say that it closed badly.

## 5. When something is wrong

1. End the app in Task Manager while it records, and start it again.
   - Expected: a bar says that it did not close properly last time. The session goes on and nothing is missing.
2. Quit. Rename `session.sqlite` in `%APPDATA%\EveDashboard\` to `keep.sqlite`, and put a text file called
   `session.sqlite` in its place. Start the app.
   - Expected: **Your data could not be opened**, with the reason, **Try again** and **Open the log**.
3. Leave it open, delete the text file, rename `keep.sqlite` back and click **Try again**.
   - Expected: the app goes on as usual.
4. Quit, disconnect from the network, start the app and mine.
   - Expected: m3 and crits count. Where ISK would be it says **Asking for prices**. Once the network is
     back the ISK appears by itself.

## 6. Sessions

**Setup.** At least three saved sessions.

1. Open **Sessions**.
   - Expected: the list is there at once, the newest on top, grouped by month. ISK fills in line by line within
     seconds; the line at the bottom says how many are still to come. Meanwhile everything answers.
2. Click a session.
   - Expected: its ISK, m3, crits, ores and refined materials. The ISK is the same as in its line in the list.
3. Look at the bar under the figures.
   - Expected: mining is green, pauses are grey, with the times of the start and the end.
4. Click a pilot, then the same one again.
   - Expected: first only their ore and what it refines into, then everybody's.
5. Hold the **Down** key for a few seconds, then **Up**.
   - Expected: the list moves along with the marked line. The session on the right follows within a second.
6. Click **Most ISK**, **Best ISK/h**, **Longest** and **Newest**.
   - Expected: a new order each time, starting at the top.
7. Type a pilot's name, then an ore, then a month such as `may 2026` in the search field.
   - Expected: only sessions that match. **All time** still counts all of them.
8. Click **Show archived**.
   - Expected: the sessions that went into a combined one appear in grey. **All time** does not change.
9. Tick three sessions and click **Compare picked**.
   - Expected: them side by side in the order you ticked them, the best ISK per hour in green.
10. Click **All time**.
    - Expected: the ISK of the last twelve months as columns, and all materials.
11. Mine while the session of today is open here.
    - Expected: it grows by itself, on the right and in the list.
12. Drag the window to less than half its width.
    - Expected: only the list. A click opens the session in its place, and **Back to sessions** returns.

## 7. Sell

1. Open **Sessions**, pick one, and click **Sell haul**.
   - Expected: **Sell** opens. Station after station comes in, the best one on top, the others with how much less
     they pay. A station that cannot say says **No prices**.
2. Click another station.
   - Expected: the materials on the right show the prices there.
3. Switch between **Buy orders**, **Sell orders** and **Split**.
   - Expected: the totals change at once, without asking for prices again.
4. In EVE, open a hangar in list view, select a few stacks of minerals and ore, and press Ctrl+C. Back in **Sell**,
   press Ctrl+V.
   - Expected: every item you copied is in the haul with its units, each worth what it sells for as it is. A line
     says so if EVE has no item of some name, or if a station has no price for one.
5. Copy again with something else selected, and click **Paste from EVE**.
   - Expected: only the new items.
6. Copy a picture and press Ctrl+V.
   - Expected: **Nothing is copied. Copy your inventory in EVE first.** The haul stays.
7. Look at the session you sold, and at **All time**.
   - Expected: both as before. Asking what a haul is worth changes no session.

## 8. Crystals and windows of their own

1. Open **Crystals** and click through the deposits, then use the **Up** and **Down** keys.
   - Expected: each shows its ores under the crystal they need, with their minerals.
2. Restart the app and open **Crystals**.
   - Expected: the deposit from before.
3. Click **Pop out** on **Sessions**, **Sell** and **Crystals**.
   - Expected: three more windows. The tabs in the first one say that the page is in its own window.
4. Snap each one into a zone with FancyZones, on the screens you like. Click **Bring back** in one, close another,
   and leave the third. Pop the first two out again.
   - Expected: both open exactly where they were.
5. With **Sell** popped out, cover it with another window and click **Sell haul** in **Sessions**.
   - Expected: the **Sell** window comes to the front with that haul.
6. Close the main window while the others are open.
   - Expected: all of them close, and the icon stays.

## 9. Export, import, delete and combine

**Setup.** At least three saved sessions, and a folder for the files. Note the ISK, m3 and pilots of the session you
use. For step 3, a session file exported from version 0.1, if you have one.

1. Open **Sessions**, pick a session and click **Export**. Save it in your folder.
   - Expected: the window offers the session's name as the file's. The bar says where the file is.
2. Click **Import** and choose that file.
   - Expected: the bar says that you have this session already. Nothing is added.
3. Import a JSON file that version 0.1 exported.
   - Expected: it opens at once, with the figures it had there.
4. Click **Delete**, then press **Escape**. Click **Delete** again, then **Keep it**.
   - Expected: a question on the right both times, and nothing is deleted.
5. Delete the session from step 1 and answer **Delete it**. Then import its file.
   - Expected: it is gone and the next one opens. After the import it is back with the figures you noted.
6. Delete a session made from gamelogs you still have, quit from the icon, and start the app again.
   - Expected: it does not come back by itself.
7. Tick two sessions, click **Combine into one**, and answer **Combine them**.
   - Expected: one session with the ISK and m3 of both together. The two are only seen with **Show archived**, and
     **All time** counts everything once.
8. Delete the combined session.
   - Expected: the question says that the two come back, and they do, as they were.
9. Import a file that is something else, such as a picture renamed to `.json`.
    - Expected: the bar says that it is not a file with a session. Nothing changes.
10. While you mine, tick the session of today and another one, and combine them.
    - Expected: nothing happens to them, and the bar says that the one of today is still under way.

**Cleanup.** Delete the files you exported.

## 10. Build from game logs

**Setup.** Gamelogs of several mining days, also in `old` if you have that folder. Delete one or two sessions of days
whose logs you still have, so that there is something to build.

1. Open **Sessions** and click **Build from game logs**.
   - Expected: a bar while it reads (a minute at most for a year and a half of logs), then the year. Saved days are
     green, days to build are blue, days without mining are dark. A day of ice alone counts as one without mining,
     since ice is not recorded.
2. Look at the list under the year.
   - Expected: each day with its time, how many pilots, and a line if part of it is saved already. Mining past
     midnight belongs to the day it began, and shows the date it ended.
3. Click a blue day, drag across a week, and use **Pick none**, **Pick all** and the ticks in the list.
   - Expected: days left out become a blue frame, and the number on the button follows.
4. Switch **Combine with saved sessions from the same day** on, then off again.
   - Expected: on, a day says which sessions it goes together with. Nothing is written yet.
5. Pick two days and click **Build 2 sessions**.
   - Expected: it counts them, then says what it added, and the days turn green. In the list each has the name of its
     day, and its ISK within a minute. Pauses are left out of the time.
6. Click **Build from game logs** again.
   - Expected: the days from step 5 stay green. Nothing can be built twice.
7. Switch **One session per day** off, pick two other days, and build.
   - Expected: one session over both. Delete it afterwards.
8. With many days to build, click **Build**, then **Cancel**.
   - Expected: it stops after the day it is at. The finished ones stay, and the line says so.
9. Start another one and close the window. Open it again from the icon after a minute.
   - Expected: it carried on, and the sessions are there.
10. Make the window narrow.
    - Expected: one month at a time, with days large enough to click.
11. Mine during all this.
    - Expected: Live goes on without missing anything.

## 11. Coming from version 0.1

**Setup:** version 0.1.5 with sessions in it, on a PC where losing them would not matter, or after copying
`%APPDATA%\EveDashboard` somewhere safe.

1. In 0.1.5 open Reports, write down the ISK and m3 of two sessions, and close it.
2. Start the new version.
   - **Expect:** it opens on Live, in the theme you had. The folder has a new file
     `session.sqlite.pre-blood-<time>.bak`.
3. Open Sessions and find the two.
   - **Expect:** the same ISK and m3.
4. Quit from the icon, and start it again.
   - **Expect:** no second backup.
5. Quit from the icon, and start 0.1.5.
   - **Expect:** it opens, with all sessions, also new ones.
6. Close it. Rename the folder `EveDashboard` to `EveMiningDashboard`, its name in the first versions, and start the
   new version.
   - **Expect:** the folder is called `EveDashboard` again and everything is there.

**Cleanup:** put your copy back if you made one.
