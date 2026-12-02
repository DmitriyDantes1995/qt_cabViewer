//******************************************************************************|
//| Project  : Aircraft training simulator                                      |
//| Software : Equipment models service RaNET                                   |
//| File Name: ModelSysOnHeader.h                                                 |
//| Copyright (c) Russian Avionics, 2009                                        |
//| ALL RIGHTS RESERVED                                                         |
//|*****************************************************************************|
//| СТБП Су-27БМ	Модель системы электропитания
//| Версия 31.07.09 - ...
//|*****************************************************************************/

#ifndef ModelSysOnHeaderH
#define ModelSysOnHeaderH

#include "ModelCommonHeader.h"

#define MODEL_PERIOD_SYSON	50
#define PLAY     1
#define PAUSE    0

#pragma pack(push,1)
struct TOUT_MODEL_SYSON {
  //Данные модели
  double   Time           		 ; // 62 Время текущее; ; ЧЧ:ММ:СС.000
	union {
	struct {
		unsigned IsprGeneratorL		: 1; // 70 0   Исправность генератора левого
		unsigned IsprGeneratorR		: 1; // 70 1   Исправность генератора правого
		unsigned AvarShina115VL     : 1; // 70 2   Аварийная шина 115В левая
		unsigned AvarShina115VR     : 1; // 70 3   Аварийная шина 115В правая
		unsigned AvarShina27V       : 1; // 70 4   Аварийная шина 27В
		unsigned PowerBort			: 1; // 74 5   "Питания борта"
		unsigned U115				: 1; // 70 6   вольтметр 115В
		unsigned U28			    : 1; // 70 7   вольтметр 28В
		unsigned U24			    : 1; // 70 8   вольтметр 24В
		unsigned U22		        : 1; // 70 9   вольтметр 22В
		unsigned U20				: 1; // 74 10  вольтметр 20В
	  };
	unsigned a;
	};
	union {
	struct {
		unsigned PowerENGL	: 1; // 74 01  Вкл. двиг. Левого
		unsigned PowerENGR	: 1; // 74 02  Вкл. двиг. Правого
		unsigned PowerSPSL	: 1; // 74 03  Вкл. СПС лев
		unsigned PowerSPSR	: 1; // 74 04  Вкл. СПС прав
		unsigned PowerARV40L: 1; // 74 05  Вкл. АРВ-40 лев
		unsigned PowerARV40R: 1; // 74 06  Вкл. АРВ-40 прав
		unsigned PowerTrim	: 1; // 74 07  Вкл. Трим.
		unsigned PowerFlap	: 1; // 74 08  Вкл. Закрылков
		unsigned PowerSTRT	: 1; // 74 09  Вкл. СТР (топливомер)
		unsigned PowerSTRR 	: 1; // 74 10  Вкл. СТР (расходомер)
		unsigned PowerIndVZ	: 1; // 74 11  Вкл. Инд. в\з
		unsigned PowerIndGS	: 1; // 74 12  Вкл. Инд. г\с
		unsigned PowerPFBANO: 1; // 74 13  Вкл. Фары пос., БАНО
		unsigned PowerRF    : 1; // 74 14  Вкл. Фары рул.
		unsigned PowerPPult : 1; // 74 15  Вкл. Подсвета пультов
		unsigned PowerPPrib : 1; // 74 16  Вкл. Подсвета приборов
		unsigned PowerZSvet : 1; // 74 17  Вкл. Залив. свет
		unsigned PowerUShas : 1; // 74 18  Вкл. Управление шасси
		unsigned PowerUTormS: 1; // 74 19  Вкл. Управление Торм. щитком
		unsigned PowerPerKol: 1; // 74 20  Вкл. Управление Передн. колесом
		unsigned PowerUTrmPar:1; // 74 21  Вкл. Управление Торм. парашютом
		unsigned PowerUKrsl : 1; // 74 22  Вкл. Управление креслом
		unsigned PowerSDU 	: 1; // 74 23  Вкл. СДУ
		unsigned PowerSAU 	: 1; // 74 24  Вкл. САУ
		unsigned PowerSAS	: 1; // 74 25  Вкл. САС
		unsigned PowerEkran	: 1; // 74 26  Вкл. Экрана
		unsigned PowerRI	: 1; // 74 27  Вкл. РИ
		unsigned PowerCO69	: 1; // 74 28  Вкл. СО-69
		unsigned PowerNAVED	: 1; // 74 29  Вкл. 11Г6 (Наведение)
		unsigned PowerOPS	: 1; // 74 30  Вкл. ОПС
		unsigned PowerSPO 	: 1; // 74 31  Вкл. СПО, АПП
		unsigned PowerSUO 	: 1; // 74 32  Вкл. СУО
		unsigned PowerSAP	: 1; // 74 33  Вкл. САП
		unsigned PowerUKV	: 1; // 74 34  Вкл. УКВ р\ст
		unsigned PowerTLK	: 1; // 74 35  Вкл. ТЛК р\ст
		unsigned PowerKV	: 1; // 74 36  Вкл. КВ р\ст
		unsigned PowerB7	: 1; // 74 37  Вкл. Б7
		unsigned PowerSPU	: 1; // 74 38  Вкл. СПУ
		unsigned PowerNPU	: 1; // 74 39  Вкл. НПУ
		unsigned PowerILS	: 1; // 74 40  Вкл. ИЛС
		unsigned PowerIPV1	: 1; // 74 41  Вкл. ИПВ1
		unsigned PowerIPV2	: 1; // 74 42  Вкл. ИПВ2
		unsigned PowerPNK	: 1; // 74 43  Вкл. ПНК
		unsigned PowerSVS	: 1; // 74 44  Вкл. СВС
		unsigned PowerSOS	: 1; // 74 45  Вкл. СОС
		unsigned PowerIKVO	: 1; // 74 46  Вкл. КВ осн.
		unsigned PowerIKVR	: 1; // 74 47  Вкл. КВ зап.
		unsigned PowerNAV	: 1; // 74 48  Вкл. БЦВМ навигации
		unsigned PowerRSBN	: 1; // 74 49  Вкл. РСБН А-317
		unsigned PowerARK	: 1; // 74 50  Вкл. АРК-22
		unsigned PowerMRP	: 1; // 74 51  Вкл. МРП А611
		unsigned PowerRV	: 1; // 74 52  Вкл. РВ-021
		unsigned PowerDA200 : 1;  // 74 53  Вкл. ДА-200
		unsigned PowerPNP   : 1; // 74 54  Вкл. ПНП-72
		unsigned PowerDKN   : 1; //        Вкл ДКН
		unsigned PowerL150  : 1; //        Вкл L150;
		unsigned PowerRLPK  : 1; // РЛПК

	};
	unsigned b		 			 ;
  };
};

struct TModelSysOn { //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок  42
  TOUT_MODEL_SYSON Out;
};

#pragma pack(pop)
#endif
