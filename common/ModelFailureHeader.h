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

struct TFailBoard
{
	union
	{
		struct
		{
			BYTE Psi_Curr	:	1;	// 01 87-00 Отказ ПсиТек_пио	//
			BYTE Psi_Set	:	1;	// 02 87-01	Отказ ПсиЗад_пио	//
			BYTE D			:	1;	// 03 87-02	Отказ Д_пио 	   //
			BYTE A_Kur		:	1;	// 04 87-03	Отказ А/Кур_пио	  //
			BYTE IKV		:	1;	// 05 87-04	Отказ ИКВ_пио	 //
			BYTE NV			:	1;	// 06 87-05	Отказ НВ_пио		//
			BYTE SVS		:	1;	// 07 87-06	Отказ СВС_пио	 //
			BYTE Ar			:	1;	// 08 87-07	Отказ Ар_пио		//
			BYTE Dr			:	1;	// 09 88-00	Отказ Др_пио		//
			BYTE Ek			:	1;	// 10 88-01	Отказ Ек_пио		//
			BYTE Eg			:	1;	// 11 88-02	Отказ Ег_пио		//
			BYTE KPP_t		:	1;	// 12 88-03	Отказ КППт_пио	  //
			BYTE KPP_k		:	1;	// 13 88-04	Отказ КППг_пио	  //
			BYTE SAU_dive	:	1;	// 14 88-05	Отказ САУпик_пио	//
			BYTE SAU_noseup	:	1;	// 15 88-06	Отказ САУкабр_пио //
			BYTE SAU_L		:	1;	// 16 88-07	Отказ САУлев_пио	//
			BYTE SAU_R		:	1;	// 17 89-00	Отказ САУправ_пио //
			BYTE SAU_dk		:	1;	// 18 89-01	Отказ САУ?к_пио   //
			BYTE SAU_dphik	:	1;	// 19 89-02	Отказ САУ??к_пио  //
			BYTE SAU_dt		:	1;	// 20 89-03	Отказ САУ?т_пио   //
			BYTE SAU_dphit	:	1;	// 21 89-04	Отказ САУ??т_пио  //
			BYTE SAU_Ny		:	1;	// 22 89-05	Отказ САУ ny_пио	 //
		};
		BYTE PIO[4];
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
			BYTE EngL_OilPress:				1;	// 64-04 Мало давление масла  лев.
			BYTE EngR_OilPress:				1;	// 64-05 Мало давление масла прав.
			BYTE EngL_Vibr:					1;	// 64-06 Вибрация левого двигателя
			BYTE EngR_Vibr:					1;	// 64-07 Вибрация правого двигателя

			BYTE EngL_JIFail:				1;	// 65-00 Отказ автоматики левого  воздухозаборника
			BYTE EngR_JIFail:				1;	// 65-01 Отказ автоматики правого воздухозаборника
			BYTE EngL_FuelPress:			1;	// 65-02 Мало давление топлива  лев.
			BYTE EngR_FuelPress:			1;	// 65-03 Мало давление топлива прав.
			BYTE EngL_Shave:				1;	// 65-04 Стружка в масле  лев.
			BYTE EngR_Shave:				1;	// 65-05 Стружка в масле прав.
			BYTE EngL_Surge:				1;	// 65-06 Помпаж  левого двигателя
			BYTE EngR_Surge:				1;	// 65-07 Помпаж правого двигателя

			BYTE EngL_SPPFail:				1;	// 66-00 Отказ СПП  лев.
			BYTE EngR_SPPFail:				1;	// 66-01 Отказ СПП прав.
			BYTE EngL_Spin:					1;	// 66-02 Раскрутка РНД  лев.
			BYTE EngR_Spin:					1;	// 66-03 Раскрутка РНД прав.
			BYTE EngL_VKAFail:				1;	// 66-04 Отказ ВКА  лев.
			BYTE EngR_VKAFail:				1;	// 66-05 Отказ ВКА  лев.
			BYTE Fuel3_NoFlow:				1;	// 66-06 Невыработка 3-го бака
			BYTE Fuel4_NoFlow:				1;	// 66-07 Невыработка 4-го бака

			BYTE EngL_JISurge:				1;	// 67-00 Помпаж в/з  лев.
			BYTE EngR_JISurge:				1;	// 67-01 Помпаж в/з прав.
/*			BYTE EngL_TurboNoCool:			1;	// 67-02 Нет охлаждения турбины  ЛЕВ
			BYTE EngR_TurboNoCool:			1;	// 67-03 Нет охлаждения турбины ПРАВ	*/
			BYTE EngL_OHeat:				1;	// 67-02 Перегрев двигателя ЛЕВ
			BYTE EngR_OHeat:				1;	// 67-02 Перегрев двигателя ПРАВ
			BYTE EngL_KPN:					1;	// 67-04 Несрабатывание КПН  ЛЕВ
			BYTE EngR_KPN:					1;	// 67-05 Несрабатывание КПН ПРАВ
// 			BYTE EngL_Surge0:				1;	// 67-06 Помпаж  левого двигателя (разрешение)
// 			BYTE EngR_Surge0:				1;	// 67-07 Помпаж правого двигателя (разрешение)
		};
		BYTE Engines[5]						 ;  // 67
	};

	union
	{ // BYTE SAU							 ;	//	68
		struct
		{
			BYTE Trim_Fail:					1;	// 68-00 Отказ МТЭ
			BYTE DamperP_Fail:				1;	// 68-01 Отказ дэмпфера тангажа
			BYTE SDU_2ch_Fail:				1;	// 68-02 Отказ 2-х подканалов СДУ
			BYTE SDU_3ch_Fail:				1;	// 68-03 Отказ 3-х подканалов СДУ
			BYTE KShAuto_Fail:				1;	// 68-04 Отказ автомата Кш
			BYTE ModeAuto_Fail:				1;	// 68-05 Отказ автомата переключения режимов
			BYTE OPRComp_Fail:				1;	// 68-06 Отказ вычислителя ОПР
			BYTE DiffFlapCtrl_Fail:			1;	// 68-07 Отказ дифференциального управления флаперонами

			BYTE DamperB_Fail:				1;	// 69-00 Отказ дэмпфера крена
			BYTE DamperY_Fail:				1;	// 69-01 Отказ дэмпфера курса
		};
		BYTE SAU[2]							 ;	// 69
	};

	union
	{ // BYTE Fuel_Hydro					 ;	// 70
		struct
		{
			BYTE Hydro1_LowPress:			1;	// 70-00 Миним. уровень в 1-й ГС
			BYTE Hydro2_LowPress:			1;	// 70-01 Миним. уровень в 2-й ГС
			BYTE Hydro1_Fail:				1;	// 70-02 Отказ 1-й ГС
			BYTE Hydro2_Fail:				1;	// 70-03 Отказ 2-й ГС
		};
		BYTE Fuel_Hydro						 ;  // 70
	};

	union
	{ // BYTE Electro						 ;  // 71
		struct
		{
			BYTE GenL_Fail:					1;	// 71-00 Отказ генер. лев
			BYTE GenR_Fail:					1;	// 71-01 Отказ генер. прав
			BYTE GenDrvL_Fail:				1;	// 71-02 Отказ привода генер. лев
			BYTE GenDrvR_Fail:				1;	// 71-03 Отказ привода генер. прав
			BYTE VUx3_Fail:					1;	// 71-04 Отказ 3-х  выпрямителей
			BYTE VUx2_Fail:					1;	// 71-05 Отказ 2-х  выпрямителей
			BYTE VUx1_Fail:					1;	// 71-06 Отказ 1-го выпрямителя
		};
		BYTE Electro						 ;  // 71
	};

	union
	{ // BYTE Avionics[2]					 ;	// 72
		struct
		{
			BYTE IKV_M_Fail:				1;	// 72-00 Отказ  основной ИКВ
			BYTE IKV_R_Fail:				1;	// 72-01 Отказ резервной ИКВ
			BYTE SVS_Fail:					1; 	// 72-02 Отказ СВС
			BYTE NavComp_Fail:				1;	// 72-03 Отказ вычислителя навигации
			BYTE Ekran_Fail:				1;	// 72-04 Отказ системы Экран
			BYTE CondSys_Fail:				1;	// 72-05 Отказ сист. Кондиц
			BYTE SOS_Fail:					1;	// 72-06 Отказ СОС
			BYTE SlatAuto_Fail:				1;	// 72-07 Отказ автомата упр. носков

			BYTE SAU_Fail:					1;	// 73-00 Отказ САУ
			BYTE DiffStabCtrl_Fail:			1;	// 73-01 Отказ дифф. упр. стабил
			BYTE SysCool_Fail:				1;	// 73-02 Отказ системы охлаждения оборудования
			BYTE SysCond_Fail:				1;	// 73-03 Отказ системы кондиционирования
			BYTE Depress:					1;	// 73-04 Разгерметизация кабины
			BYTE Flowmeter_Fail:			1;	// 73-05 Отказ расходомер
			BYTE RadioUKV_Fail:				1;	// 73-06 Отказ УКВ Р/С (командной)
			BYTE RadioTLK_Fail:				1;	// 73-07 Отказ ТЛК Р/С

			BYTE RadioKV_Fail:                    1;	// 74-00 Отказ КВ Р/С
			BYTE OPU_Fail:					1;	// 74-01 Отказ ОПУ
			BYTE B27_Fail:					1;	// 74-02 Отказ Б27
			BYTE R098_Fail:					1;	// 74-03 Отказ Р-098
			BYTE AVSK_Fail:					1;	// 74-04 Отказ АВСК
			BYTE Radar_Fail:				1;	// 74-05 Отказ РЛС
			BYTE SUO_Fail:					1;	// 74-06 Отказ СУО
			
		};
		BYTE Avionics[3]				 	 ;	// 74
	};

	union
	{ // BYTE Gear_Pitot					 ;	// 75
		struct
		{
			BYTE PitotS_Fail:				1;	// 75-00 Отказ ПВД (статика)
			BYTE GearMain_Stuck:			1;	// 75-01 Невыход отдной из опор шасси
			BYTE GearNose_Stuck:			1;	// 75-02 Невыход носовой опоры шасси
			BYTE Wheel_Popped:				1;  // 75-03 Разрушение пневматика
			BYTE GearIndic_Fail:			1;	// 75-04 Отказ индикации шасси
			BYTE PitotD_Fail:				1;	// 75-05 Отказ ПВД (динамика)
			BYTE Chute_Out:					1;	// 75-06 Непреднамеренный выход ТП
			BYTE JI_Icing:					1;	// 75-07 Обледенение в/з
		};
		BYTE Gear_Pitot						 ;	// 75
	};

  union
  { // BYTE Service							 ;	// 76
		struct
		{
			BYTE FullRepair:				1;	// 76-00 Полный ремонт РМЛ
		};
		BYTE Service						 ;	// 76
  };
};	// SIZE IS 12 //

struct TModelFailure{ //Область данных модели
  TModelHeader ModelHeader; //Обязательный заголовок
  TContrl  Cntr;					// 62
  TOUT_MODEL_FAILURE Out_1;         // 63
  TOUT_MODEL_FAILURE Out_2;         // 75
  TFailBoard PIO_205;               // 87
};

#pragma pack(pop)
#endif
