/*
 CeimGS - DOC interrupt interface

 Pending interrupt state and oscillator-slot operations.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_DOC_IRQ_H
#define CEIMGS_DOC_IRQ_H

#include <stdint.h>
#include <stdbool.h>

/* Scan-level candidate: one request presented at a time, next-slot ack.
 * Zero initialized state is idle. No CPU instruction timing is implied. */
typedef struct CeimGSDocIrq
{
    uint32_t pending;
    unsigned presented;
    bool active;
} CeimGSDocIrq;

void CeimGS_DocIrqRaise(CeimGSDocIrq *irq, unsigned voice);
void CeimGS_DocIrqControlWrite(CeimGSDocIrq *irq, unsigned voice);
/* After an oscillator visit (0..31) or refresh slot (32,33).
 * Returns acknowledged oscillator, or -1. */
int CeimGS_DocIrqEndSlot(CeimGSDocIrq *irq, unsigned slot);

#endif
