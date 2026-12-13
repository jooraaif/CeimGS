/*
 CeimGS - Player contact mailbox

 Reconstruct the native mailbox for player contact events and responses.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#include "rastan_player_contact_mailbox.h"

void Rastan_PlayerContactClearTransient(
    RastanPlayerContactMailbox *mailbox)
{
    if (mailbox == 0)
        return;

    mailbox->supportFlag = 0u;
    mailbox->deltaX = 0u;
    mailbox->deltaY = 0u;
    /* Shipping $8C24 does not clear DP $A6. */
}

void Rastan_PlayerContactAddX(
    RastanPlayerContactMailbox *mailbox, uint16_t rawDelta)
{
    if (mailbox == 0)
        return;
    mailbox->deltaX = (uint16_t)(mailbox->deltaX + rawDelta);
}

void Rastan_PlayerContactSetSupport(
    RastanPlayerContactMailbox *mailbox, uint16_t rawSupportY)
{
    if (mailbox == 0)
        return;
    mailbox->supportFlag = RAST_PLAYER_SUPPORT_ACTIVE;
    mailbox->supportY = rawSupportY;
}

void Rastan_PlayerContactFromCyclicBarrier(
    RastanPlayerContactMailbox *mailbox,
    uint16_t collisionX,
    uint16_t playerX)
{
    uint16_t correction;

    if (mailbox == 0)
        return;

    /* $6A14: unsigned compare of collisionX+3 against player X. */
    if ((uint16_t)(collisionX + 3u) < playerX)
        correction = (uint16_t)(collisionX + 12u - playerX);
    else
        correction = (uint16_t)(collisionX - playerX - 4u);

    Rastan_PlayerContactAddX(mailbox, correction);
}

void Rastan_PlayerContactFromSlidingWall(
    RastanPlayerContactMailbox *mailbox,
    uint16_t collisionX,
    uint16_t playerX)
{
    Rastan_PlayerContactAddX(
        mailbox, (uint16_t)(collisionX + 14u - playerX));
}

void Rastan_PlayerContactFromFloatingRock(
    RastanPlayerContactMailbox *mailbox,
    uint16_t objectY,
    uint16_t oldDisplacement,
    uint16_t newDisplacement)
{
    if (mailbox == 0)
        return;

    /* $7268: support Y is the fixed rock Y minus 8. */
    Rastan_PlayerContactSetSupport(mailbox, (uint16_t)(objectY - 8u));

    /* $7274..$7283: A0 += post-update high(STEP1) - saved pre-update high(STEP1). */
    Rastan_PlayerContactAddX(
        mailbox, (uint16_t)(newDisplacement - oldDisplacement));
}

void Rastan_PlayerContactFromOscillatingRock(
    RastanPlayerContactMailbox *mailbox,
    uint16_t objectY,
    uint16_t newDisplacement)
{
    if (mailbox == 0)
        return;

    /*
     * $7357 executes CLC immediately before SBC $0C, so the support reference
     * is objectY - newDisplacement - 1, not ordinary objectY-displacement.
     */
    Rastan_PlayerContactSetSupport(
        mailbox, (uint16_t)(objectY - newDisplacement - 1u));
}

void Rastan_PlayerContactFromRopeTarget(
    RastanPlayerContactMailbox *mailbox,
    uint16_t targetX,
    uint16_t targetY,
    uint16_t playerX,
    uint16_t playerY)
{
    if (mailbox == 0)
        return;

    /* $788F/$7898 are STA, not ADC: rope attachment owns the final correction. */
    mailbox->deltaX = (uint16_t)(targetX - playerX);
    mailbox->deltaY = (uint16_t)(targetY - playerY);
}

bool Rastan_PlayerContactHasSupport(
    const RastanPlayerContactMailbox *mailbox)
{
    return mailbox != 0 && (int16_t)mailbox->supportFlag < 0;
}

uint16_t Rastan_PlayerContactSupportSnapY(
    const RastanPlayerContactMailbox *mailbox)
{
    if (mailbox == 0)
        return 0u;
    return (uint16_t)(mailbox->supportY - RAST_PLAYER_SUPPORT_Y_OFFSET);
}

void Rastan_PlayerContactApplyPreDispatch(
    const RastanPlayerContactMailbox *mailbox,
    uint16_t *playerX,
    uint16_t *playerY)
{
    if (mailbox == 0 || playerX == 0 || playerY == 0)
        return;

    *playerX = (uint16_t)(*playerX + mailbox->deltaX);
    *playerY = (uint16_t)(*playerY + mailbox->deltaY);

    /* $8C11..$8C1C: object support overrides the already-applied Y delta. */
    if (Rastan_PlayerContactHasSupport(mailbox))
        *playerY = Rastan_PlayerContactSupportSnapY(mailbox);
}
