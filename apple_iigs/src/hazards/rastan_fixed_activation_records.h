/*
 CeimGS - Fixed activation records interface

 Types and declarations for fixed activation records.
 Reconstructed from the original Apple IIgs implementation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef RASTAN_FIXED_ACTIVATION_RECORDS_H
#define RASTAN_FIXED_ACTIVATION_RECORDS_H

#include <stdint.h>
#include "rastan_stage_orchestration.h"

typedef struct RastanFixedActivationRecordDef
{
    uint16_t section;
    uint16_t recordOffset;
    uint16_t triggerX;
    uint16_t triggerY;
    uint16_t callback;
} RastanFixedActivationRecordDef;

enum
{
    RAST_FIXED_ACTIVATION_RECORDS = 163
};

extern const RastanFixedActivationRecordDef
    g_rastanFixedActivationRecords[RAST_FIXED_ACTIVATION_RECORDS];

/* Final RASTAN2 $03:E446 initial state word for each normalized record. */
extern const uint16_t
    g_rastanFixedActivationInitialState[RAST_FIXED_ACTIVATION_RECORDS];

/*
 * Half-open indexes into g_rastanFixedActivationRecords:
 * records for section S are [g_sectionRecordStart[S], g_sectionRecordStart[S+1]).
 */
extern const uint16_t g_rastanSectionRecordStart[13];

#endif
