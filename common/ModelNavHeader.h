/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelNavHeader.h                                                  |
| Copyright (c) Russian Avionics, 2006                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************/

#ifndef ModelNavHeaderH
#define ModelNavHeaderH

#include "ModelCommonHeader.h"

#define  NAVMODEL_SHMEM_NAME   "NavSharedMemory"
#define  ERR_NAV_NOEVENT	1
#define  ERR_NAV_NULLEVENT	2
#define	 ERR_NAV_DT_BIG   	4
#define  ERR_NAV_DT_TO_BIG 	8
#define  Npar1 71
#define  NAV_BASE_VER		1

#define	DELTA_T_NAV	1./6. //время интегрирования при реальном времени

#pragma pack(push, 1)
//union TNavErrors{      //ошибки
//	struct{
//		unsigned  NoSharedMem	:1, //не удается подключиться к общей памяти
//							NoTimerEvent :1, //ошибка создания события таймера
//							TimeSetEvent	:1, //ошибка TimeSetEvent
//							WaitTimeEvent:1, //превышено время ожидания события от таймера больше 30 раз
//							NoConsole	:1; //консоль не создана
//		};
//	unsigned Had; //если не 0, то есть ошибки
//};
//union TNavSU1MVK {
//	struct	{
//		 unsigned int
//			rez0		 		:8,
//			sbros				:1, // 9р - сброс
//			VK_obn      :1, // 10 - ВК/ОБН
//			vozvrat			:1, // 11 - Возврат
//			RM1					:1, // 12 - РМ №1
//			RM2					:1, // 13 - РМ №2
//			RM3					:1, // 14 - РМ №3
//			PPM_Aer1    :1, // 15 - ППМ/АЭР №1
//			PPM_Aer2    :1, // 16 - ППМ/АЭР №2
//			PPM_Aer3    :1, // 17 - ППМ/АЭР №3
//			korRSBN     :1, // 18 - коррекция от РСБН
//			daln40			:1; // 19 - Д<40 км
//			};
//			unsigned int two_words;
//};
union  pu_t
{
 struct
	  {
	  unsigned char num:4;
	  unsigned char set:1;
	  unsigned char res:3;
	  };
  unsigned char pu_b;
};
union TNavSU2MVK {
	struct	{
		 unsigned int
			rez0				:8,
			povtZah			:1,       // 9 повторный заход на посадку
			rez1				:1,
			PdtvVozvr		:1,       // 11 подтверждение возврата
			podgNorm		:1,       // 12 подготовка нормальная (для индикации)
			soglMK			:1,       // 13 выставка магн. курса (согласование МК)
			posadka			:1,       // 14 Посадка
			podgNorm0		:1;       //  подготовка нормальная
			};
			unsigned int two_words;
};
	union TNavRSBN{
		struct {
			WORD lmp_rsbn_aer				 : 4;		// Лампы АЭР: 1-АЭР1, 2-АЭР2, 4-АЭР3, 8-АЭР4
			WORD lmp_rsbn_reset			 : 1;		// Лампа Сброс
			WORD lmp_rsbn_corr			 : 1;	    // Лампа Корр.
			WORD reserve1					 	 : 2;
			WORD lmp_rsbn_wpt				 : 3;		// Лампы ППМ: 1-ППМ1, 2-ППМ2, 4-ППМ3
			WORD lmp_rsbn_ro				 : 1;		// Лампа РО
			WORD lmp_rsbn_return		 : 1;		// Лампа Возврат
			WORD lmp_rsbn_range			 : 1;		// Лампа Д меньше 40км
			WORD reserve2					 	 : 2;
		}; WORD rsbn;
	};
	struct TNavPU187{
			union{
				struct {         		//сигнал:

					unsigned int	ppm		:1, //ППМ
											aer			:1, //АЭР
											vozvr		:1, //ВОЗВР
											chk			:1, //ЧК
											upravl	:1, //УПРАВЛ
											marshr	:1, //МАРШР
											kombin	:1, //КОМБИН
											putev		:1, //ПУТЕВ
											udx30		:1, //УД х 30
											rm			:1, //РМ
											kor_rm	:1, //КОР. РМ
											zona		:1, //ЗОНА
											pz_lh 	:1, //индикатор кнопки ПЗ ЛЕВ
											pz_rh 	:1, //индикатор кнопки ПЗ ПРАВ
											nt_manual	:1,	// индикатор кнопки НТ РУЧН.
											rm_manual :1,	// индикатор кнопки РМ РУЧН.
											course180	:1, // индикатор кнопки Курс+180
											leftOn	:1,//включен левый индикатор
											RightOn	:1,//включен правый индикатор
											ChkOn		:1,//включен ЧК индикатор
											typerm 	:1,//Переключатель МАЯК : НЕ НАПР.-0, НАПР.-1
											ChkOn2	:1;//включен ЧК индикатор на 2 кабине
				}Signal;
				unsigned int Signal0;
			};
			unsigned char 	leftNum,  //цифра на левом индикаторе(АЭР или ППМ)
											rightNum; //цифра на правом индикаторе(РМ)
			unsigned char 	numChk;   //№ ЧК
			unsigned char		numChk2;  //№ ЧК на 2 кабине
	};
	 struct TNavSUV
	 {
			double Dnt;		//dalnost km
			double psint;		//azimut rad  (0-2pi)
			unsigned long SU1;	//slovo upravlenya(analog 111 ARINC)
			double psizax;		//kurs zakhoda rad (0-2pi)
			double Dupr;		//dalnost uprezhdenya km
			double psiz;		//zadanny kurs rad (0-2pi)
			//unsigned long PCel1;    //priznaki celi1(analog 150 ARINC)
			double ficel1;          //shirota celi1 rad
			double lmcel1;          //dolgota celi1 rad
			unsigned char RadRPB1;  //radius RPB km celi1
			unsigned char tip_rits1; //1-rts,rits celi1
			unsigned char litera1;  //litera celi1
			//unsigned long RPCel1;   //priznaki celi1(analog 153 ARINC)
			//unsigned long PCel2;    //priznaki celi2(analog 154 ARINC)
			double ficel2;          //shirota celi2 rad
			double lmcel2;          //dolgota celi2 rad
			unsigned char RadRPB2;  //radius RPB km celi2
			unsigned char tip_rits2; //1-rts,rits celi2
			unsigned char litera2;  //litera celi2
			//unsigned long RPCel2;   //priznaki celi2(analog 157 ARINC)
			double Z;					// koordinata Z km
			char 	 LBP;					//liniya boevogo puti
			double fi;				//shirota  rad
			double lm;				//dolgota  rad
			double dpsi;			//psiiet-psipriv rad  (0-2pi)
			double psiiet;		//istinnyi kurs rad
			unsigned long brk300;   //slovo brk c adresom 300
			double Ha;				//vysota absol m
			double Hotn;			//vysota otnosit m
			double Vist;			//skorost istinnaya m/s
			double Vy;			 	//vert skorost m/s
			double FPU;				//FPU rad (0-2pi)
			double Vn;				//sev sost putevoi skorosti m/s
			double Ve;				//vost sost putevoi skorosti m/s
			unsigned long SU2;//slovo upravlenya(analog 340 ARINC)
			double Ac;	      //azimut celi ot RLS rad (0-2pi)
			double Dc;				//dalnost celi ot RLS km
			char netcel;			//priznak net celi ot RLS
			double Un;				//sev sost vetra m/s
			double Ue;				//vost sost vetra m/s
			double dV_ksi;		//popravka k skorosti INS m/s
			double dV_eta;		//popravka k skorosti INS m/s
			double A_ins;			//ugol INS rad (0-2pi)
			double fint;			//shirota NT rad
			double lmnt;			//dolgota NT rad
	 };

//struct TNavMilData
//{
////   unsigned short Flags;
//	 unsigned short Data [32];
//};
struct TModelNav
{ //Область данных модели
	union{
	struct{
	TModelHeader ModelHeader;
	//	TNavMilData  GroupOut[4];//выдача 4-x групповых команд
	//----
	struct{
		double 	Dnt, 			// дальность до Навигационной Точки(НТ) в км
						psint,		// пелинг на НТ (Азимут) в Рад.
						Dc,				// дальность до цели
						Ac,	    	// азимут цели
						Hc,				// высота над целью
						psiZ,   	// курс заданный в рад.
						dHv,			// отклонение от зад. высоты, м
						dZ,				// отклонение от траэктории, м
						psii,			// курс истинный в рад
						FPU,			// ФПУ
						psili,  	// заданный путевой угол в рад.
						fiet,			// широта текущая в рад.
						lmet, 		// долгота текущая в рад.
						Vn,Ve,Vy,	// составляющие скорости
						Un, Ue, 	// составляющие ветра
						fint,			// широта НТ в рад.
						lmnt;			// долгота НТ в рад.
		short 	CHKzap;		// номер частотно-кодового канала РСБН, десятичное число

		TNavSU2MVK 	SU2mvk;	// слово управления 2 для подсветки ламп
		TNavPU187	  SU1mvk;
	 // TNavSU1MVK				SU1mvk; // слово управления пульта 1 (ЩУ-РК) (для подсвечивания)
		union{
			struct{
				unsigned int
				PPMC			:1,	// ППМ - цель
				PZM				:1,	// ПЗ на маршруте
//				Pos				:1,	// посадка
				LBP				:1,	// линия боевого пути
				ReadyPsiZ	:1,
				ReadyPsii	:1,
				ReadyDnt 	:1,
				RMIBaseQuery:1, // запрос на передачу БД (для РМИ)
				IsprNAV			:1, // исправность комплекса
				schislSVS		:1; // счисление СВС
//				IsprRS:1;       //признак истинности радиостанции
//				RejUpr_Marsh:1, //реж упр.
//				RejUpr_Vozvr:1,
//				RejUpr_Pos:1,
//				RejUpr_PrNa:1,
//				RejUpr_PZMarsh:1,
//				RejUpr_PZPos:1,
//				RejUpr_Vzlet:1;
			}RK;
			unsigned ForStSize;
		};
		double 	Zt, 		// Скорость dZ
						PsiZah;	// Курс захода в Рад.


		//TNavErrors Errors;
//		double  RSFreq;       //частота радиостанции
//		float		inARKFreq;//частота в АРК
//		float   VorIlsFreq;// частота ВОР/ИЛС
//		unsigned char N_Marsh; //номер маршрута
		float 	ModelTime;//261 суммарное время интегрирования модели (считается в коротком цикле)
		unsigned int outm1[Npar1+20+2];
		//   0 -  061	|| 1  - 0101..... 24 - 0136
		//                 25 - 0142..... 29 - 0146
		//                 30 - 0210,31-0211,32-0214

		//                 33 - 0222,34-0224,35-0226,36-0230
		//                 37 - 0231,38-0232,39-0234,40-0235
		//                 41 - 0236,42-0237,43-0240,44-0241
		//                 45 - 0242,46-0243,47-0332,48-0336
		//                 49 - 0337,
		//                 50 - 0351....54-0355
		//                 55 - 0215, 56 - 0216
		//                 57 - 0300, 58 - 0301
		//                 59 - 0361  60 - 0362
		// новое           61-  0340  62 - 0147
		//                 63-  0150  64 - 0151
		//                 65-  0375  66 - 0376
		//                 67-  0377  68 - 0201
		//                 69-  0202  70 - 0203
		//
		//  старое         70 -001,72-002,73-003

         TNavSUV NVGSUV;
		 pu_t a313_6M_WPT;
		 pu_t a313_6M_AER;
		 pu_t a313_6M_RB;
		 pu_t a313_6M_CT;
		 pu_t a313_6M_MODE;
		 unsigned char VIMVND_mode;		 			//режим работы с аппаратурой VIM VND
		 unsigned long VIM_033,VIM_034,VND_035;    // слова управления аппаратурой VIM VND


	}Out;
	//----
	};
	char ForStSize0[2000];
	};
		//BYTE BD[MaxModelDataSize-2000];
};
#pragma pack(pop)
#endif
