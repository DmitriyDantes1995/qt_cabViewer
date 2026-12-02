#ifndef ModelFailureHeaderH
#define ModelFailureHeaderH

#include "ModelCommonHeader.h"

#define	MODEL_PERIOD_FAILURE	100

#pragma pack(push,1)

struct TContrl
{                                   // 62
  union
  {
	struct
	{
		BYTE Visible	:	1;	// 62-0 разрешение видимости ОСНОВНОЙ формы "Отказов"
		BYTE Control	:	1;  // 62-1 разрешение управления ОСНОВНОЙ формой "Отказов"
	};
	BYTE Controls;
  };
};

struct TOUT_MODEL_FAILURE {
	union
	{ // BYTE Engines[]						 ;	// 63
		struct
		{ // ENGINES
			BYTE EngL_Fail:					1; 	// 63-00 Разрушение левого двигателя
			BYTE EngR_Fail:					1; 	// 63-01 Разрушение правого двигателя
			BYTE EngL_Stop:					1; 	// 63-02 Самовыключение левого двигателя
			BYTE EngR_Stop:					1; 	// 63-03 Самовыключение правого двигателя
			BYTE EngL_Fire:					1; 	// 63-04 Пожар в отсеке левого двигателя
			BYTE EngR_Fire:					1;  // 63-05 Пожар в отсеке правого двигателя
			BYTE EngL_KRDFail:				1;	// 63-06 Отказ КРД левого  двигателя
			BYTE EngR_KRDFail:				1;	// 63-07 Отказ КРД правого двигателя

			BYTE EngL_OilTemp:				1;	// 64-00 Рост температуры масла в системе левого двигателя
			BYTE EngR_OilTemp:				1;	// 64-01 Рост температуры масла в системе правого двигателя
			BYTE EngL_FuelTemp:				1;	// 64-02 Перегрев топлива лев.
			BYTE EngR_FuelTemp:				1;	// 64-03 Перегрев топлива прав.
			BYTE EngL_KPNFail:				1;	// 64-04 Несрабатывание КПН лев.  двиг.
			BYTE EngR_KPNFail:				1;	// 64-05 Несрабатывание КПН прав. двиг.
			BYTE EngL_Vibr:					1;	// 64-06 Вибрация левого двигателя
			BYTE EngR_Vibr:					1;	// 64-07 Вибрация правого двигателя

			BYTE EngL_JIFail:				1;	// 65-00 Отказ автоматики левого  воздухозаборника
			BYTE EngR_JIFail:				1;	// 65-01 Отказ автоматики правого воздухозаборника
			BYTE EngL_JIRes:				1;	// 65-02 Левый  воздухозаб. на резерве
			BYTE EngR_JIRes:				1;	// 65-03 Правый воздухозаб. на резерве
			BYTE EngL_NoCool:				1;	// 65-04 Отсутствие охлаждения, Т левого  двигателя
			BYTE EngR_NoCool:				1;	// 65-05 Отсутствие охлаждения, Т правого двигателя
			BYTE EngL_Surge:				1;	// 65-06 Помпаж  левого двигателя
			BYTE EngR_Surge:				1;	// 65-07 Помпаж правого двигателя
		};
		BYTE Engines[3]						;  // 63
	};
  
	union
	{ // BYTE SAU								 	;	//	66
		struct
		{
			BYTE DamperY_Fail:				1;	// 66-00 Отказ демпфера курса
			BYTE DamperR_Fail:				1;	// 66-01 Отказ демпфера крена
			BYTE SDU_2ch_Fail:				1;	// 66-02 Отказ 2 подканалов СДУ
			BYTE ResSdCh_Fail:				1;	// 66-03 Отказ резерв. бок канала
			BYTE KShAuto_Fail:				1;	// 66-04 Отказ автомата Кш
		};
		BYTE SAU							 ;
	};

	union
	{ // BYTE Fuel_Hydro					 ;	// 67
		struct
		{
			BYTE Hydro1_LowPress:			1;	// 67-00 Миним. уровень в 1-й ГС
			BYTE Hydro2_LowPress:			1;	// 67-01 Миним. уровень в 2-й ГС
			BYTE Hydro1_Fail:				1;	// 67-02 Отказ 1-й ГС
			BYTE Hydro2_Fail:				1;	// 67-03 Отказ 2-й ГС
		};
		BYTE Fuel_Hydro						 ;  // 67
	};
  
	union
	{ // BYTE Electro							 	;  // 68
		struct
		{
			BYTE GenL_Fail:					1;	// 68-00 Отказ генер. лев
			BYTE GenR_Fail:					1;	// 68-01 Отказ генер. прав
			BYTE GenDrvL_Fail:				1;	// 68-02 Отказ привода генер. лев
			BYTE GenDrvR_Fail:				1;	// 68-03 Отказ привода генер. прав
			BYTE VUx1_Fail:					1;	// 68-04 Отказ 1 выпрямителя	// Может лучше Л/П???
			BYTE VUx2_Fail:					1;	// 68-05 Отказ 2-х выпрямителей
		};
		BYTE Electro						 ;  // 68
	};
  
	union
	{ // BYTE Avionics[2]						 	;	// 69
		struct
		{
			BYTE IKV_M_Fail:				1;	// 69-00 Отказ  основной ИКВ
			BYTE IKV_R_Fail:				1;	// 69-01 Отказ резервной ИКВ
			BYTE SVS_Fail:					1; 	// 69-02 Отказ СВС
			BYTE OPRComp_Fail:				1;	// 69-03 Отказ вычислителя ОПР
			BYTE FlaperonCtrl_Fail:			1;	// 69-04 Отказ управл. Флапер
			BYTE CondSys_Fail:				1;	// 69-05 Отказ сист. Кондиц
			BYTE SOS_Fail:					1;	// 69-06 Отказ СОС
			BYTE SlatAuto_Fail:				1;	// 69-07 Отказ автомата упр. носков

			BYTE SAU_Fail:					1;	// 70-00 Отказ САУ
			BYTE DiffStabCtrl_Fail:			1;	// 70-01 Отказ дифф. упр. Стабил
			BYTE B7_Fail:					1;	// 70-02 Отказ Б7
			BYTE B27_Fail:					1;	// 70-03 Отказ Б27
			BYTE P515_BS_Fail:				1;	// 70-04 Отказ П-515(БС)
			BYTE P515_BCK_Fail:				1;	// 70-05 Отказ П-515(БЦК)
			BYTE SA_TLF_Fail:				1;	// 70-06 Отказ СА-ТЛФ
			BYTE SA_TLK_Fail:				1;	// 70-07 Отказ СА-ТЛК

			BYTE SCV_Fail:					1;	// 71-00 Отказ СЦВ
			BYTE R_098_Fail:				1;	// 71-01 Отказ Р-098
			BYTE KV_Fail:					1;	// 71-02 Отказ КВ
			BYTE L1_Fail:					1;	// 71-03 Отказ Л1
			BYTE L2_Fail:					1;	// 71-04 Отказ Л2
			BYTE _6202_Fail:				1;	// 71-05 Отказ 6202
			BYTE _6203_Fail:				1;	// 71-06 Отказ 6203
			BYTE N001_Fail:					1;	// 71-07 Отказ Н001

			BYTE A313_Fail:					1;	// 72-00 Отказ А-313
			BYTE _10PM_Fail:				1;	// 72-01 Отказ 10ПМ
		};
		BYTE Avionics[4]					 ;	// 69
	};

	union
	{ // BYTE Gear_Pitot					 ;	// 73
		struct
		{
			BYTE AInt_Icing:				1;	// 73-00 Обледенение в/заб
			BYTE GearMain_Stuck:			1;	// 73-01 Невыход отдной из опор шасси
			BYTE GearNose_Stuck:			1;	// 73-02 Невыход носовой опоры шасси
			BYTE Wheel_Popped:				1;  // 73-03 Разрушение пневматика
			BYTE GearIndic_Fail:			1;	// 73-04 Отказ индикации шасси
		};
		BYTE Gear_Pitot						 ;	// 73
	};

  union
  { // BYTE Service							 ;	// 74
		struct
		{
			BYTE FullRepair:				1;	// Полный ремонт РМЛ
		};
		BYTE Service						 ;	// 74
  };
};	// SIZE IS 13 //

struct TModelFailure{ //Область данных модели
  TModelHeader ModelHeader; //Обязательный заголовок
  TContrl  Cntr;					// 62
  TOUT_MODEL_FAILURE Out_1;           // 63
  TOUT_MODEL_FAILURE Out_2;           // 76
};

#pragma pack(pop)
#endif
