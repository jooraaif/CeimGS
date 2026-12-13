/*
 CeimGS - Ending sequence interface

 Lifetime and update interfaces for the production ending presentation.
 See LEGAL.md for copyright and licensing information.
*/

#ifndef CEIMGS_OUTRO_H
#define CEIMGS_OUTRO_H

#include "session.h"

typedef struct CeimGSOutro CeimGSOutro;
CeimGSOutro *CeimGS_OutroBegin(CeimGSSession *session);
/* Called by the production loop; drawing uses the independent audio clock.
 * Native END phase changes consume the
 * actual sequencer cursor, not elapsed host approximations of song sections. */
int CeimGS_OutroStep(CeimGSOutro *outro);
void CeimGS_OutroDestroy(CeimGSOutro *outro);
unsigned CeimGS_OutroStage(const CeimGSOutro *outro);
unsigned CeimGS_OutroCreditScroll(const CeimGSOutro *outro);

#endif
