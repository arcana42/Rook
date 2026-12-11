ROOK FOR WINDOWS 11 x64

Double-click Rook-Windows11-x64.exe to play. All card artwork is embedded in the executable.
You sit at South and partner with North. West, North and East are computer
players. Use Help > How to play for the rules, or press F1 during a game.

Playing
  Use the minus and plus buttons to set your bid. Click Bid or Pass.
  If you win the bid, click five cards to raise them, confirm the nest,
  and choose a trump suit. You can lower a selected card by clicking it again.
  Click a card to play it. When following suit, unavailable cards appear dim.
  Left and Right select a playable card. Enter or Space plays it.
  Tab and Shift+Tab move between buttons. Space activates a focused button.
  Game > Fast play shortens the pause between computer turns.
  F2 starts a new match after confirmation. F3 shows the last completed trick.

Rules
  This game uses four-player partnership tournament Rook (Kentucky Discard).
  Clubs, diamonds, spades and hearts serve as the four Rook colors. J, Q, K
  and A rank 11, 12, 13 and 14. The Joker serves as the Rook Bird.
  The target is 300 points. If everyone passes, the next dealer redeals.
  Compass seats remain fixed for the match.
  Rules reference: Hasbro, Official Rook Tournament Rules
  https://www.hasbro.com/common/instruct/Rook_1988.pdf

Building from the C source
  On Windows, extract the entire source ZIP. Add LLVM-MinGW's bin directory
  to PATH and run build.cmd. The resulting game is build\Rook-Windows11-x64.exe.
  The build also accepts x86_64-w64-mingw32-gcc and x86_64-w64-mingw32-windres on PATH.
  The distributed 64-bit executable uses LLVM-MinGW 20240619 (MSVCRT).
  It targets Windows 11 on x64 processors, and uses the system GDI+, GDI and Win32 APIs.
  https://github.com/mstorsjo/llvm-mingw/releases/tag/20240619

  rook.c           Win32 window, menus, buttons, input and turn timing
  game.c, game.h   Portable C rules and computer players
  table.c, table.h Table layout, hit testing and card drawing
  rook.rc          Embeds cards.png, rook.ico and rook.manifest

Card artwork
  Card faces use the public-domain Vector Playing Cards artwork from
  https://github.com/hayeah/playing-cards-assets . The accompanying license
  is in CARD-ART-LICENSE.txt. The table, blue bird backs and icon were made
  for this game.
