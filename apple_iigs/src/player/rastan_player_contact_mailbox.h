/*
 CeimGS - Player contact mailbox interface

 Types and declarations for player contact mailbox.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_PLAYER_CONTACT_MAILBOX_H
#define RASTAN_PLAYER_CONTACT_MAILBOX_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Final retail direct-page player-contact mailbox:
 *
 *   $A0 signed X correction / displacement
 *   $A2 signed Y correction / displacement
 *   $A4 negative => object-supplied support is active
 *   $A6 support reference Y, meaningful while $A4 is negative
 *
 * DODCBS producers run before the type-$00 player controller.  Pass 38 then
 * applies $A0/$A2, optionally snaps Y from $A6, dispatches Action1, and only
 * afterwards clears $A4/$A0/$A2.  $A6 is deliberately not cleared there.
 */
typedef struct RastanPlayerContactMailbox
{
    uint16_t deltaX;      /* DP $A0 */
    uint16_t deltaY;      /* DP $A2 */
    uint16_t supportFlag; /* DP $A4 */
    uint16_t supportY;    /* DP $A6 */
} RastanPlayerContactMailbox;

enum
{
    RAST_PLAYER_SUPPORT_ACTIVE = 0xFFFFu,
    RAST_PLAYER_SUPPORT_Y_OFFSET = 25u
};

/* $00E3 reset and $8C24 post-dispatch clear both clear A4/A0/A2 only. */
void Rastan_PlayerContactClearTransient(
    RastanPlayerContactMailbox *mailbox);

/* Raw helpers preserve exact 16-bit wraparound. */
void Rastan_PlayerContactAddX(
    RastanPlayerContactMailbox *mailbox, uint16_t rawDelta);
void Rastan_PlayerContactSetSupport(
    RastanPlayerContactMailbox *mailbox, uint16_t rawSupportY);

/* Type $1A collision response at $6A14..$6A43. */
void Rastan_PlayerContactFromCyclicBarrier(
    RastanPlayerContactMailbox *mailbox,
    uint16_t collisionX,
    uint16_t playerX);

/* Type $32 response at $6B6D..$6B7F. */
void Rastan_PlayerContactFromSlidingWall(
    RastanPlayerContactMailbox *mailbox,
    uint16_t collisionX,
    uint16_t playerX);

/* Type $44 response at $7258..$7285. */
void Rastan_PlayerContactFromFloatingRock(
    RastanPlayerContactMailbox *mailbox,
    uint16_t objectY,
    uint16_t oldDisplacement,
    uint16_t newDisplacement);

/* Type $46 response at $7339..$7361. newDisplacement is post-update. */
void Rastan_PlayerContactFromOscillatingRock(
    RastanPlayerContactMailbox *mailbox,
    uint16_t objectY,
    uint16_t newDisplacement);

/* Type $52 attached/follow path at $788F/$7898 overwrites, not accumulates. */
void Rastan_PlayerContactFromRopeTarget(
    RastanPlayerContactMailbox *mailbox,
    uint16_t targetX,
    uint16_t targetY,
    uint16_t playerX,
    uint16_t playerY);

bool Rastan_PlayerContactHasSupport(
    const RastanPlayerContactMailbox *mailbox);
uint16_t Rastan_PlayerContactSupportSnapY(
    const RastanPlayerContactMailbox *mailbox);

/* Exact Pass-38 pre-dispatch application; does not clear the mailbox. */
void Rastan_PlayerContactApplyPreDispatch(
    const RastanPlayerContactMailbox *mailbox,
    uint16_t *playerX,
    uint16_t *playerY);

#endif
