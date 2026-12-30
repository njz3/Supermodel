/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
 ** Copyright 2003-2026 The Supermodel Team
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 ** FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 ** more details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * ScoreSync.h
 *
 * The games' score tables kept with a score server (ScoreSync, ScoreServer),
 * optional and off by default: its best scores are in the game when it starts
 * and while it runs, the game's new ones are sent to it.
 *
 * Supermodel knows nothing of the tables. It sends the backup RAM to
 *
 *   POST http://SERVER/supermodel/scores/GAME?event=start|play|sync|stop&cabinet=NAME
 *
 * and the server, which knows each game's tables, answers lines of text:
 *
 *   watch OFFSET LENGTH   (hex) a table: the backup RAM is sent again when it
 *                         changes;
 *   area OFFSET LENGTH    (hex) another part the server may write, not looked
 *                         at for changes: a table's checksum, its copy;
 *   mirror OFFSET LENGTH ADDRESS FORM  a working copy the game has of a part
 *                         of the backup RAM, in the main CPU's memory: raw, low
 *                         (bytes 2 and 3 of each word) or swap (3 and 2);
 *   version NUMBER        (hex) the scores' version;
 *   write OFFSET BYTES    (hex) bytes to put in the backup RAM (start, sync).
 *
 * The rest of the backup RAM holds the game's settings: a write must be inside
 * the declared ranges (watch and area, those that touch being one). If one is
 * not, none of the answer's is made, as a table without its checksum would be
 * lost. A mirror must be inside them too, and its copy inside the main CPU's
 * working RAM, else it is left out. The log says the ranges and what is refused.
 * This is against a server's mistakes: a server can still declare too much.
 *
 * While the game runs, GET .../supermodel/scores/GAME gives the version every
 * few seconds; when it changes the backup RAM is sent (sync) and the bytes to
 * write are put in it and in its copies, between two frames, so that the game
 * compares a new score with up to date tables. Not for a while after the game
 * itself changed a table: the player may be entering a name in it.
 *
 * 404, at any time: a game without tables, nothing more is sent. Without an answer the
 * game runs with its own NVRAM, tried again later: no score is lost.
 */

#ifndef INCLUDED_SCORESYNC_H
#define INCLUDED_SCORESYNC_H

#include <string>

class IEmulator;

namespace ScoreSync
{
  // After the NVRAM is loaded, before the game runs: the server's scores put
  // in the backup RAM. server: "host:port" or "http://host:port", empty: off
  void Start(IEmulator *emulator, const std::string &server, const std::string &cabinet, unsigned timeoutMs);

  // After each frame: a table that changed is sent, by a thread of its own
  void Frame(IEmulator *emulator);

  // The game over: what was not sent yet. Call it after the NVRAM is saved: it
  // waits for the server, and no longer changes the backup RAM
  void Stop(IEmulator *emulator);
}

#endif  // INCLUDED_SCORESYNC_H
