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
 * NetAuto.h
 *
 * Automatic link (-net-auto): the machines started with the same game on one
 * local network find each other, so no address or port has to be written.
 *
 * Each machine says on its network (a UDP broadcast) that it runs the game.
 * The first one started opens a session of NetAutoWait milliseconds; the
 * machines started during that time join it. When it ends, each one has a
 * number (1 for the first started, then 2, 3...; those started within the
 * same two seconds or so, in the order of their addresses) and the machines make the
 * net board ring in the order of their numbers: each sends to the next one,
 * the last to the first (or each to the one before it, see lastFirst). The
 * machines started after the session ended open another one, and make another
 * ring. A machine that finds no other one runs alone.
 *
 * A machine that left a ring which still runs and is started again takes its
 * place in it again, at once. The place is an address and a port, since the
 * machine before it sends there: a machine with another address cannot take it.
 *
 * Machine k listens on PortIn + k - 1, so several machines can also run on
 * one computer (a test).
 */

#ifndef INCLUDED_NETAUTO_H
#define INCLUDED_NETAUTO_H

#include <functional>
#include <string>

struct NetAutoResult
{
  bool        linked = false;   // false: alone
  int         number = 0;       // 1.., this machine's place in the ring
  int         count = 0;        // machines in the ring
  std::string nextAddress;      // the next machine
  unsigned    nextPort = 0;
  unsigned    portIn = 0;       // this machine's port
};

/*
 * NetAutoFind(game, basePort, udpPort, waitMs, card, status):
 *
 * Finds the other machines running the game. status() is called a few times
 * a second with a short text for the window title; it returns false to stop
 * (the machine then runs alone).
 *
 * lastFirst: 1 sends to the last machine, each other one to the one before it.
 * Model 2's communication board numbers the machines against the direction
 * of the ring (the other boards, along it); a game whose settings (the
 * NVRAM of machine k) hold its car's number needs the board's to be the same.
 * Super GT 24h does not get past its network check otherwise.
 */
NetAutoResult NetAutoFind(const std::string &game, unsigned basePort, unsigned udpPort, unsigned waitMs,
                          const std::string &card, bool lastFirst, const std::function<bool(const std::string &)> &status);

// Stops saying that the machine runs (at exit)
void NetAutoStop();

#endif  // INCLUDED_NETAUTO_H
