//******************************************************************************|
//| Project  : Aircraft training simulator                                      |
//| Software : Equipment models service RaNET                                   |
//| File Name: ModelVoiceSysHeader.h                                            |
//| Copyright (c) Russian Avionics, 2009                                        |
//| ALL RIGHTS RESERVED                                                         |
//|*****************************************************************************|
//| СТБП Су-27БМ	Модель РЕЧЕВОГО ИНФОРМАТОРА
//| Версия 31.07.09 - ...
//|*****************************************************************************/
#ifndef ModelVoiceSysHeaderH
#define ModelVoiceSysHeaderH

#include "ModelCommonHeader.h"

#define MODEL_PERIOD_VOICESYS	25//50
#define PLAY     1
#define PAUSE    0

#pragma pack(push,1)
struct TOUT_MODEL_VOICESYS {
  //Данные модели
  double   Time           		 ; // 62 Время текущее; ; ЧЧ:ММ:СС.000
  unsigned NUMBER_RI             ; // 70 Номер СОБЫТИЯ модели РИ
  unsigned hyper ModelVoiceSys   ; // 74 Комплексное слово признаков модели РИ
  unsigned FrameCount			 ; // 82
  unsigned PowerRI:             1; // 86 Питание РИ
  unsigned Extrennost:			1; // признак экстренного прерывания текущего
  								   // воспроизведения моделью Sound (в случае нажатия на кнопку Рация) 
};

struct TModelVoiceSys{           //Область данных модели
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
  TOUT_MODEL_VOICESYS Out;
};

#pragma pack(pop)
#endif
