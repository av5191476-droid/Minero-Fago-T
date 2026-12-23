#include "fsw.h"
void energia_paso(void)
{
    if (!E.pausa_energia && E.s.carga < param(P_CARGA_PAUSA))        { E.pausa_energia = true;  evento(EV_ENERGIA, 1); }
    else if (E.pausa_energia && E.s.carga > param(P_CARGA_REANUDA))  { E.pausa_energia = false; evento(EV_ENERGIA, 0); }
    if (E.s.carga < param(P_CARGA_SEGURO) && E.modo != M_SEGURO)     { evento(EV_ENERGIA, 2); mision_modo(M_SEGURO); }
    E.ahorro = E.pausa_energia || E.modo == M_SEGURO;
    E.a.cargas_no_esenciales = !E.ahorro;
    E.a.petalos_abiertos = true;
}
