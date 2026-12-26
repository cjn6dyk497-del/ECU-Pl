#pragma once

// Os seis efeitos do Coro que vêm depois do bloco de afinação. Cada motor recebe
// estéreo e escreve no mesmo buffer, sem latência. Ordem de uso: prepare, setParams
// a cada bloco (com o ppq do início dele) e process.

#include "fx/Vocoder.h"
#include "fx/Grit.h"
#include "fx/Radio.h"
#include "fx/Chop.h"
#include "fx/Reverse.h"
#include "fx/Halo.h"
