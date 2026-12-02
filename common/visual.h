#ifndef visualH
#define visualH

#include <math.h>
#include <algorithm>
#include "su27data.h"

#define DEF_VISUAL_TARGETS_10_PARAMS_MSG    5696 //(5696)Пакет целей для визуализации
#define DEF_VISUAL_TARGETS_20_PARAMS_MSG    5697 //(5697)Пакет целей для визуализации
#define DEF_VISUAL_TARGETS_30_PARAMS_MSG    5698 //(5698)Пакет целей для визуализации
#define DEF_VISUAL_EXTERNAL_VIEW_MSG    	355  //( 355)Пакет внешнего наблюдателя для визуализации
#define DEF_VISUAL_ILS_MSG			    	356  //( 356)Пакет ИЛС для визуализации
#define DEF_VISUAL_INIT_PARAMS_MSG	    	357  //( 357)Пакет НУ для визуализации
#define DEF_VISUAL_SYSTEM_MSG	    		358  //( 358)Пакет моделей для визуализации
#define DEF_VISUAL_PRIBOR_AJUST_MSG	    	360  //( 360)Пакет юстировок для визуализации приборной доски (выдача прогреммой InstrAdjust)
#define DEF_VISUAL_NSC_AJUST_MSG   	        361  //( 361)Пакет юстировок для визуализации НСЦ (выдача прогреммой NSCAdjust)
#define DEF_VISUAL_NSC_MSG	    	   	    362  //( 362)Пакет для визуализации от модели НСЦ
#define DEF_VISUAL_PRIBOR_MSG	    	    363  //( 363)Пакет для визуализации приборной доски
#define DEF_VISUAL_AJUST_MSG   	        	364  //( 364)Пакет юстировок для экранов визуализации (выдача прогреммой ScreenAdjust)
#define DEF_VISUAL_IPV_MSG   	    	    365  //( 365)Пакет ИПВ
#define DEF_VISUAL_IPV2_MSG   	    	    366  //( 365)Пакет ИПВ(2-я кабина) 
#define DEF_VISUAL_ILS_VRML_MSG	    	    385  //( 385)Пакет ИЛС для ВРМЛ
#define DEF_VISUAL_MFDVP_MSG   	    		386  //( 386)Пакет режимов ТВ и РЛ_ВП для МФИ

#define DEF_VISUALOUT_SYSTEM_MSG    		0x167  //( 359)Пакет от визуализации для моделей
#define DEF_VISUALOUT_L_SCREEN_MSG  		0x16E  //( 366)Пакет от компьютера формирующего картинку для левого экрана
#define DEF_VISUALOUT_R_SCREEN_MSG	    	0x16F  //( 367)Пакет от компьютера формирующего картинку для правого экрана
#define DEF_VISUALOUT_LL_SCREEN_MSG		    0x170  //( 368)Пакет от компьютера формирующего картинку для левого левого экрана
#define DEF_VISUALOUT_RR_SCREEN_MSG 		0x171  //( 369)Пакет от компьютера формирующего картинку для правого правого экрана
#define DEF_VISUALOUT_PRIBOR_MSG	    	0x172  //( 370)Пакет от компьютера приборной доски
#define DEF_VISUALOUT_MFI_MSG   		    0x173  //( 371)Пакет от компьютера МФИ/ИПВ
#define DEF_VISUALOUT_VRML_MSG   		    0x174  //( 372)Пакет от компьютера визуализации ВРМЛ
#define DEF_VISUALOUT_EXTERNAL_VIEW_MSG	    0x175  //( 373)Пакет от компьютера внешнего наблюдателя

#define DEF_DIAG_PC 						0x180  //Пакет диагностики от компьютеров

#ifndef DTR
#define DTR( a ) ( (a)*M_PI/180.0 )
#endif
#ifndef RTD
#define RTD( a ) ( (a)/M_PI*180.0 )
#endif

#pragma pack( push, 1 )
struct HEAD_{
		unsigned short type,length;
};

struct CVisualObjectData	// (Длина = 128 байт)
{	// Структура "Цель" (объект структуры - объект любого типа цели)
	int          cnt;   //(  0) "Контрольная сумма"
	unsigned int type;	//(  4) Тип цели:
	double lat, lon;	//(  8) Широта, долгота цели (градусы)
	float h;			//( 24) Высота цели над уровнем моря (м)
	float vel;			//( 28) Истинная скорость цели (м/с)
	float psi, tet, gam;//( 32) Курс, тангаж, крен цели (градусы)

	union
	{
		struct
		{	// Параметры цели //( 44)
			unsigned int target_state   : 6; // Состояние объекта:
			unsigned int move_state     : 2; // Состояние движения объекта:
			unsigned int state_ident    : 1; // Госопознавание:
			unsigned int jammer         : 2; // Помехопостановщик:
			// Параметры механизации объекта
			unsigned int n_gear         : 1; // "1" - носовая стойка шасси выпущена
			unsigned int l_gear         : 1; // "1" - левая   стойка шасси выпущена
			unsigned int r_gear         : 1; // "1" - правая  стойка шасси выпущена
			unsigned int flaps          : 1; // "1" - закрылки выпущены
			unsigned int noski          : 1; // "1" - носки крыла выпущены
			unsigned int air_breake     : 1; // "1" - тормозные щитки выпущены
			// Светотехнические параметры механизации объекта
			unsigned int bano           : 1; // "1" - навигационные огни включены
			unsigned int land_light     : 1; // "1" - посадочная фара включена
			unsigned int taxi_light     : 1; // "1" - рулежная фара включена
			//оружие
			unsigned int rez_pusk    : 1; // (21) "Резервный пуск"
			unsigned int avar_sbros  : 1; // (22) "Аварийный сброс"
			unsigned int ld_on       : 1; // (23) признак включения ЛД
			unsigned int shtanga_dz  : 1; // (24) признак выпуска штанги ДЗ
			unsigned int ne_vzriv    : 1; // (25) невзрыв
			unsigned int no_lockon   : 1; // (26) срыв захвата
			unsigned int dr          : 1; // (27) зона пуска НАР, ВПУ
			unsigned int podsvet     : 1; // (28) включен лазерный подсвет
			unsigned int gorka       : 1; // (29) "Горка"
			unsigned int use_ik      : 1; // (30) идет выброс ЛТЦ (противодействие тепловым ракетам)
			unsigned int use_do      : 1; // (31) идет выброс ДО (противодействие радийным ракетам)
			unsigned int shtanga_dz_light : 1; // (32) признак подсвета штанги ДЗ
		};
		unsigned int a0[2];
	};
    short attacked; //( 52) номер атакуемой цели
    int   suo[12];  //( 54) Состояние подвесок
	unsigned char gun_cnt; //(102) счетчик патронов ВПУ
	unsigned char code_ab; //(103) код АБ
	float otnos_ab; //(104) относ АБ
	float ref_h; //(108) рефренсная высота
	short attacked_suo[8]; //(112)

};	//(Длина = 128 байт)

struct CTargets10MSG : public HEAD_ // size = 1282
{
	CVisualObjectData trgt[10];	// Список информации о 10-ти целях (любых - возд+ушных и наземных)
	CTargets10MSG(){type = DEF_VISUAL_TARGETS_10_PARAMS_MSG;length = sizeof(CTargets10MSG);};
	CTargets10MSG(unsigned short _type){type = _type;length = sizeof(CTargets10MSG);};
};

struct CSystemMSG : public HEAD_ // size = 104
{
	short owner; //(  0) Номер "владельца" из списка возд.объектов. Owner = 0!
	short res0; //(2)
	int    rm_type; //(4) тип навигационной точки
	double rm_lat, rm_lon; //(8)(16) координаты навигационной точки
    int   res1[2];  //( 24) резерв
	float FiV, FiG; //( 32) Положение прицельной марки
    double gndaim_lat, gndaim_lon; //( 40) координаты наземной цели
    float sppu_ang; //( 56) резерв
	char  ols_TR;   //( 60) ОЛС "Электронное увеличение"
	char  ols_GM;   //( 61) ОЛС "Глубина ТВ/ТПВ"
	unsigned char N_IK;  //( 62) счетчик патронов ЛТЦ
	char  res2[1];  //( 63) резерв
	float ols_tvu_hfov; //( 64) резерв
	float ols_tvu_vfov; //( 68) резерв
	int   res3[4];  //( 72) резерв
	union{ //( 88)
		struct
		{
			unsigned int fuel_tank_f : 1; // ( 1) наличие подфюзеляжного топливного бака
			unsigned int fuel_tank_l : 1; // ( 2) наличие левого подкрыльевого топливных баков
			unsigned int fuel_tank_r : 1; // ( 3) наличие правого подкрыльевого топливных баков
			unsigned int r4          : 1; // ( 4) "Резервный пуск"
			unsigned int r5          : 1; // ( 5) "Аварийный сброс"
			unsigned int r6          : 1; // ( 6) признак включения ЛД
			unsigned int r7          : 1; // ( 7) признак выпуска штанги ДЗ
			unsigned int airf_marker : 1; // ( 8) Маркер на аэродроме
			unsigned int r9          : 1; // ( 9) невзрыв
			unsigned int r10         : 1; // (10) срыв захвата
			unsigned int r11         : 1; // (11) зона пуска НАР, ВПУ
			unsigned int r12         : 1; // (12) включен лазерный подсвет
			unsigned int ils_center  : 1; // (13) рисуем ИЛС на центральном экране
			unsigned int ils_proj    : 1; // (14) рисуем ИЛС на внешним проектором
			unsigned int ils_rmi     : 1; // (15) рисуем ИЛС на РМИ
			unsigned int ils_ipv     : 1; // (16) рисуем ИЛС на МФИ - дублирование			
			unsigned int ols_tpv     : 1; // (17) ОЛС "Включение ТПВ"
			unsigned int ols_neg_ir  : 1; // (18) ОЛС "Негатив/позитив ИК"
			unsigned int tuning      : 1; // (19) Отрисовка юстировочных символов
			unsigned int parachute   : 2; // (20) Состояние тормозного парашюта
			unsigned int ils_ipv2    : 1; // (22) рисуем ИЛС на МФИ - дублирование на МФИ2
		} RK;
        int a0[2];
	};
	int res4[2]; //( 96)
	CSystemMSG(){type = DEF_VISUAL_SYSTEM_MSG;length = sizeof(CSystemMSG);};

};

struct CInitParamsMSG : public HEAD_ // size = 200
{
	// Широта, долгота центра визуальной базы данных
	double VisDB_origin_Latitude, VisDB_origin_Longtitude; // Масштабированное целое (отрицательные значения в доп.коде): 32р-знак, 31р-180град.
	// Время, дата
	struct CTimeDate
	{
		int tm_min;     /* minutes after the hour - [0,59] */
		int tm_hour;    /* hours since midnight - [0,23] */
		int tm_mday;    /* day of the month - [1,31] */
		int tm_mon;     /* months since January - [1,12] */
		int tm_year;    /* years */
	} TimeDate;
	 union{
	  struct{
	   // состояние атмосферы
	   unsigned int HighCloudCover : 1;//( 1)наличие "атмосферных" облаков
	   unsigned int CloudCover : 1;	//( 2)наличие сплошного облачного покрова
	   unsigned int Clouds : 1;	//( 3)Наличие кучевых облаков
	   unsigned int Fog : 1;//( 4) Наличие тумана
	   unsigned int Airfield_ligth        : 1; //( 5)Наличие аэродромных огней
	   unsigned int Airfield_ligth_psi    : 1; //( 6)Аэродромные огни с обратным курсом
	   unsigned int Night : 1; //( 7)признак "Ночь" - видны огни городов
	   unsigned int Rain : 1; //( 8) дождь
	   unsigned int Snow : 1; //( 9) снег
	   unsigned int Winter : 1; //(10) снежный покров - зима
	   unsigned int Pause : 1; //(11) пауза (надпись на центральном канале
	  };
	 int   AthmosphereState;
	};
	float HighCloudCoverAlt;  // высота  "атмосферных" облаков (м)
	float CloudCoverAlt;       // высота  сплошного облачного покрова (м)
	float CloudCoverThickness; // толщина сплошного облачного покрова (м)
	float CloudsAlt;                    // высота  сплошного облачного покрова (м)
	float CloudsThickness;              // толщина сплошного облачного покрова (м)
	double CloudsLat, CloudsLon; // координаты центра зоны облачности (масштабированное целое, град.)
	float CloudsSize;                   // размеры зоны облачности (м)
	float FogFar;  // Дальняя граница видимости в тумане (м)
	int   ZoneNumber;
	float WindX, WindY; // направление ветра
	// параметры наблюдателя
	unsigned char ObsType;
	unsigned char Reserve0[3];
	int  ObsAimIndex;
	float ObsSpeed;
	short ObsRadius;
	short ObsElev;
	// смещение начала координат
	double WorldOffsetX, WorldOffsetY; // (116) (124)
	// координаты для расчета небосклона
	float SkyDome_origin_Latitude, SkyDome_origin_Longtitude; // (132) (136)

	int Reserve[19];//Резерв
	CInitParamsMSG(){type = DEF_VISUAL_INIT_PARAMS_MSG;length = sizeof(CInitParamsMSG);};
};
// НСЦ
struct CNSCParamsMSG : public HEAD_
{
	int		FrameCount;
	int		x, y, z; // положение датчика (мм)
	float	a, e, r; // углы датчика (град)
	union{
	 struct{
		int  reserve1 : 9;
		int  FTrans   : 1;//Юстировка передатчика
		int  FSensor  : 1;//Юстировка датчика
		int  FReset   : 1;//Сброс юстировок
		int  FReady   : 1;//Готовность НСЦ
		int  reserve2 : 1;
		int  circle   : 1; // заполняется в VisAdapt
		int  cross	  : 1; // заполняется в VisAdapt
		int  adjust	  : 1; // выдавать пакет юстировок
	 };
		int		RK;
	};
	CNSCParamsMSG(){type = DEF_VISUAL_NSC_MSG;length = sizeof(CNSCParamsMSG);};
};

// Юстировки НСЦ
struct CNSCAdjustMSG : public HEAD_
{
	float m_fL; // расстояние от центра передатчика до экрана
	float m_fH; // разница высот центра экрана и цетра передатчика

	float m_fScreenWidth;  // ширина экрана, в метрах
	float m_fScreenHeight; // высота экрана, в метрах
	float m_fHfov; // угол экрана по горизонтали, в градусах
	float m_fVfov; // угол экрана по вертикали,   в градусах
	float m_fHorizOffset; // смещение горизонта относительно верха экрана, в градусах

	int		RK;

	CNSCAdjustMSG(){type = DEF_VISUAL_NSC_AJUST_MSG;length = sizeof(CNSCAdjustMSG);};
};

struct CInstrumentData
{
public:
	CInstrumentData()
	{
		memset( this, 0, sizeof(CInstrumentData) );
	}
public:
	float m_fValue[8]; // 0
	int   m_iRK[2];    // 32
};

enum VFInstrumentType
{
	symPublic
};

struct CDublicateInstrumentMSG : public HEAD_ // size = 1124
{
	CInstrumentData sym[28];
	CDublicateInstrumentMSG(){type = DEF_VISUAL_PRIBOR_MSG;length = sizeof(CDublicateInstrumentMSG);};
};

struct CILSIPVMSG : public HEAD_ // size = 1480
{
	data_SEI data;
	CILSIPVMSG(){type = DEF_VISUAL_ILS_MSG;length = sizeof(CILSIPVMSG);};
	CILSIPVMSG(unsigned short _type){type = _type;length = sizeof(CILSIPVMSG);};
};

struct CExtViewMSG : public HEAD_ // size = 46
{
    union //(0)
    {
        struct
        {
            unsigned char rk_type : 8; // 
            unsigned char rk_spy  : 1; // 9р -
        };
		unsigned int rk[2]; // слово разовых команд.
    };
    double lat, lon; //(8),(16)
    float  h; //(24)
    float  psi, tet, gam; //(28),(32),(36)
    float  hfov, vfov; //(40),(44)
    float  res[4];

	CExtViewMSG(){type = DEF_VISUAL_EXTERNAL_VIEW_MSG;length = sizeof(CExtViewMSG);};
};

struct CMFDVPParamsMSG : public HEAD_ // size = 400
{
	double lat, lon;		// (4) Широта, долгота точки наблюдателя для МФИ (градусы)
	float h;				// (20) Высота точки наблюдателя для МФИ над уровнем моря (м)
	float psi, tet, gam;	// (24) Курс, крен, тангаж точки наблюдателя для МФИ (градусы)

	float znear, zfar, fog_near, fog_far; // (36) (40) (44) (48)
	float hfov, vfov; // (52) (56)
	float left, right, bottom, top; // (60) (64) (68) (72)

	union // (76)
	{
		struct
		{
			unsigned int rk_tv        : 1; // 1 режим ТВ - рисуем большой крест
			unsigned int rk_rz        : 1; // 2 ТВГСН в захвате - рисуем маленький крест
			unsigned int rk_rl_map    : 1; // 3 РЛ картографирование
			unsigned int rk_rk_ck     : 1; // 4 система координат РЛ картинки
			unsigned int rk_rl_scale  : 3; // 5-7 масштаб РЛ картинки
			unsigned int rk_rl_contr  : 2; // 8-9 контраст РЛ картинки
			unsigned int rk_rl_update : 1; //10 флаг обновления РЛ картинки
			unsigned int rk_tv_29t    : 1; //11 ТВ картинка от Х-29Т
			unsigned int rk_tv_3min   : 1; //12 ТВ картинка - зебра
			unsigned int rk_rl_setka  : 1; //13 РЛ картинка - секторная сетка
			unsigned int rk_rl_kadr   : 1; //14 РЛ картинка - кадр
			unsigned int rk_rl_tx     : 1; //15 РЛ излучение
			unsigned int rk_ols       : 1; //16 режим ОЛС ВП - рисуем рамки и т.п.
			unsigned int rk_ols_mode  : 3; //17-19 режим ОЛС
			unsigned int rk_ols_strob : 2; //20-21 размер строба захвата (разрыва перекрестия)
			unsigned int rk_tv_num    : 3; //22-24 номер подвески с которой идет ТВ-сигнал
			unsigned int rk_rl_psp_ta : 1; //25 РЛ ПСП TA
			unsigned int rk_rl_psp_tf : 1; //26 РЛ ПСП TF
			unsigned int rk_rl_psp_rst: 1; //27 РЛ очистка кадра ПСП
			unsigned int rk_rl_met_wx : 1; //28 РЛ метео WX/WT
			unsigned int rk_rl_met_wv : 1; //29 РЛ метео WV
			unsigned int rk_invert    : 1; //30 Инверсия изображения
			unsigned int rk_rl_freeze : 1; //31 "Заморозка" РЛИ
			unsigned int rk_clear     : 1; //32 пустой кадр
		};
		unsigned int rk[1];
	};
	// Время, дата. В режиме ТВ совпадает с нач.условиями, в режиме РЛ 22.06.2006 (условно).
	struct CTimeDate // (80)
	{
		unsigned char tm_min;     // minutes after the hour - [0,59]
		unsigned char tm_hour;    // hours since midnight - [0,23]
		unsigned char tm_mday;    // day of the month - [1,31]
		unsigned char tm_mon;     // months since January - [1,12]
		int tm_year;    // years
	} TimeDate;
	union // (88)
	{
		struct
		{
			// состояние атмосферы. В режиме ТВ совпадает с нач.условиями, в режиме РЛ все нули.
			unsigned int HighCloudCover : 1;//наличие "атмосферных" облаков
			unsigned int CloudCover : 1;	//наличие сплошного облачного покрова
			unsigned int Clouds : 1;	//Наличие кучевых облаков
			unsigned int Fog : 1;// Наличие тумана
		};
		int   AthmosphereState;
	};
	float dmin, dmax, hvof; // (92) (96) (100)
	float pang; // (104)
	float d_res, a_res; // (108) (112)
	int   rl_cnt; // (116)
	float clearance; // (120)
	float speed_vec; // (124)
	float h_rv; // (128)
	float Vist; // (132)
	char rl_gain; // (136) // усиление РЛИ
	union // (137)
	{
		struct
		{
			unsigned short rk_rl_PrcuIND  : 1; //  1 ПИ макркера "крест"; для назначения целей
			unsigned short rk_rl_Cpks1    : 1; //  2 ПИ метки цели ПКС1
			unsigned short rk_rl_Cpks2    : 1; //  3 ПИ метки цели ПКС2
			unsigned short rk_rl_PvbPKS1  : 1; //  4 ПИ метки "цель выбрана" цели ПКС1
			unsigned short rk_rl_PvbPKS2  : 1; //  5 ПИ метки "цель выбрана" цели ПКС1
			unsigned short rk_rl_PlowEv   : 1; //  6 признак для  "подними антенну" МЕТЕО
			unsigned short rk_rl_Pstumii  : 1; //  7 ПИ строба УМ
			unsigned short rk_rl_PindCTT  : 1; //  8 ПИ ромба для цели на сопровождении (применяется в сндцнп и смдцнп)
			unsigned short rk_rl_PindVc1  : 1; //  9 ПИ вектора НЦ1  (применяется в сндцнп и смдцнп)
			unsigned short rk_rl_PindVc2  : 1; // 10 ПИ вектора НЦ2  (применяется в сндцнп и сндцнп), зеленый
			unsigned short rk_rl_Ppci     : 1; // 11 ПИ ПЦ(програмной цели, наземной точки. метка в виде синего кружочка. Координаты - те же, что передаются в БРЛС, от навигации???)
			unsigned short rk_rl_NR       : 1; // 12 "НР"
			unsigned short rk_ols_vv      : 1; // 13 ОЛС ВВ
			unsigned short rk_res1        : 3; // 14-16
		};
		unsigned short rk1[1];
	};
	char rl_gain_brightness; // (139) коэффициент яркости РЛИ (число от -1.0 до 1.0, приведенное к диапазону -127 +127)
	float dc_map, az_map; // (140) (144) Положение центра зоны картографирования
	union // (148)
	{
		struct {
			char rli_zone_az  ; // Положение центра зоны картографирования по азииуту [-90...90] град
			char rli_zone_size; // Размер зоны картографирования по азииуту [0...90] град
			char rli_vizir    ; // Положение луча визирования в зоне картографирования по азииуту [-90...90] град
			char rli_res2     ;

			short fPosCrossMarkXVp; // координата перекрестия (по короткой стороне МФИ)[-239 .. 239] пкс
			short fPosCrossMarkYVp; // координата перекрестия (по длинной стороне МФИ) [-239 .. 239] пкс

			short fPosPksNcVertVp1; // положение 1-ой наземной цели поставленной на ПКС (по короткой стороне МФИ)[-239 .. 239] пкс
			short fPosPksNcVertVp2; // положение 2-ой наземной цели поставленной на ПКС (по короткой стороне МФИ)[-239 .. 239] пкс
			short fPosPksNcHorVp1 ; // положение 1-ой наземной цели поставленной на ПКС (по длинной стороне МФИ) [-239 .. 239] пкс
			short fPosPksNcHorVp2 ; // положение 2-ой наземной цели поставленной на ПКС (по длинной стороне МФИ) [-239 .. 239] пкс

			short fPosPointAxVp   ; // координата точки А строба УМ (по короткой стороне МФИ)[-384 .. 384] пкс
			short fPosPointAyVp   ; // координата точки А строба УМ (по длинной стороне МФИ)[-384 .. 384] пкс
			short fPosPointBxVp   ; // координата точки B строба УМ (по короткой стороне МФИ)[-384 .. 384] пкс
			short fPosPointByVp   ; // координата точки B строба УМ (по длинной стороне МФИ)[-384 .. 384] пкс
			short fPosPointCxVp   ; // координата точки C строба УМ (по короткой стороне МФИ)[-384 .. 384] пкс
			short fPosPointCyVp   ; // координата точки C строба УМ (по длинной стороне МФИ)[-384 .. 384] пкс
			short fPosPointDxVp   ; // координата точки D строба УМ (по короткой стороне МФИ)[-384 .. 384] пкс
			short fPosPointDyVp   ; // координата точки D строба УМ (по длинной стороне МФИ)[-384 .. 384] пкс

			short	fPosCttX      ; // координата ромба (по короткой стороне МФИ)[-384 .. 384] пкс
			short	fPosCttY      ; // координата ромба (по длинной стороне МФИ) [-384 .. 384] пкс

			short	fPosVelocityVectorX1 ; // координата начала вектора скорости (по короткой стороне МФИ) [-384 .. 384] пкс
			short	fPosVelocityVectorX2 ; // координата начала вектора скорости (по короткой стороне МФИ) [-384 .. 384] пкс
			short	fPosVelocityVectorY1 ; // координата начала вектора скорости (по длинной стороне МФИ)  [-384 .. 384] пкс
			short	fPosVelocityVectorY2 ; // координата начала вектора скорости (по длинной стороне МФИ)  [-384 .. 384] пкс
			short	fVelocityVectorAngle1; // угол наклона вектора скорости [-180 ... +180] град, (относительно вертикали МФИ, т.е. напр.на центр зоны)
			short	fVelocityVectorAngle2; // угол наклона вектора скорости [-180 ... +180] град, (относительно вертикали МФИ, т.е. напр.на центр зоны)
		};
		int pos[12];
	};
	float lod_scale; // (196)
	unsigned int SlRlSmtVp; // (200)
	short fPosSmtTagX[32]; // (204) координата движущейся цели (по короткой стороне МФИ)[-384 .. 384] пкс
	short fPosSmtTagY[32]; // (268) координата движущейся цели (по длинной стороне МФИ) [-384 .. 384] пкс
	short fPosPcNtVpX; // (332) положение ПЦ(програмной цели, наземной точки)  (по короткой стороне МФИ) [-384 .. 384] пкс
	short fPosPcNtVpY; // (334) положение ПЦ(програмной цели, наземной точки)  (по длинной стороне МФИ)  [-384 .. 384] пкс
	short olsCrossX, olsCrossY; // (336) положение прицельного перекрестия УП ОЛС [-480 .. 480] пкс
	float gam_stab; // (340)
	unsigned char SlRlSmtVpType[32]; // (344) Слово описание цели ВП
	short RlX35cnt; // (376) Счетчик времени для Х-35Э (если отрицательный, то не отображается)
	short res4; // (378)
	float res3[5]; // (380)
	CMFDVPParamsMSG(){type = DEF_VISUAL_MFDVP_MSG;length = sizeof(CMFDVPParamsMSG);};
};

//------------------ Выходные параметры визуализации ------------------------
struct CVisualOutObjectData	// (Длина = 20 байт)
{	// данные о цели, формируемые системой визуализации
	union    //(  0) разовые команды
	{
		struct {
			unsigned int state     : 8; //( 0, 0р) состояние объекта
			unsigned int res_0     : 24;
		};
		struct {
			unsigned int res_1     : 2;
			unsigned int crushed   : 1; //2р - цель уничтожена
			unsigned int hitted    : 1; //3р - в цель попала ракета/снаряд
			unsigned int res_2     : 28;
		};
		int l;
	};
	int   cnt     ; //(  4) "Контрольная сумма"
	float h       ; //(  8) высота рельефа под объектом
	int   aim_los ; //( 12) прямая видимость целей (номер бита - номер цели, 0-й бит не используется, 1-й бит - ВРМЛ и т.д.)
	int   res_10[1]; //( 16)
};

struct CVisualSysParamsMSG : public HEAD_ // size = 680
{
	int CNT; //(  4) счетчик пакетов
	union    //(  8)
	{
		struct {
			unsigned int TerrainLoading : 1; //( 8, 1р) признак загрузки террейна
			unsigned int tv_cell   : 1; //( 8, 2р) признак измерения дальности и высоты цели для ТВГСН
			unsigned int refueling : 1; //( 8, 3р) признак стыковки с танкером дозаправки
			unsigned int ld_data   : 1; //( 8, 4р) признак истинности дальности от ЛД
			unsigned int Danger    : 1; //( 8, 5р) транспарант DANGER режима ПСП TF.
			unsigned int res_0     : 27;
		}RK; int l;
	};
	float ld_Dc    ; //( 12) дальность от ЛД
	float ld_Hc    ; //( 16) высота точки сколки ЛД
	float extview_h; //( 20) высота для внешней точки наблюдения
	CVisualOutObjectData rm_obj; //(24) маяк РСБН, АРК и т.п.
	double time; //( 44)
	int res_1[7];   //( 52)
	CVisualOutObjectData trgt[30]; //( 80)

	CVisualSysParamsMSG(){type = 0;length = sizeof(CVisualSysParamsMSG);};
};
#pragma pack( pop )

/*
	Для пересчета геодезических координат объектов в прямоугольные координаты используется ф-ция bl2xy().
	Геодезические координаты в радианах
	Прямоугольные координаты в метрах

	m_dOriginLat, m_dOriginLon - широта и долгота точки привязки текущей зоны полетов
	m_sOriginZone - номер географической зоны текущей зоны полетов
	
	В первую очередь вычисляется номер геогр.зоны и прямоугольные коорд. точки привязки текущей зоны полетов
	m_sOriginZone = bl2xy( m_dOriginLat, m_dOriginLon, m_dOriginY, m_dOriginX, -1 );

	Расчет относительных прямоуг.координат объекта
	m_dLat, m_dLon - широта и долгота объекта
  	bl2xy( m_dLat, m_dLon, m_vPos.y, m_vPos.x, g_sOriginZone );
	m_vPos.x -= g_dOriginX;
	m_vPos.y -= g_dOriginY;



	Для пересчета прямоугольных координат объектов в геодезические координаты используется ф-ция xy2bl().
	Геодезические координаты в радианах
	Прямоугольные координаты в дециметрах
*/
#define PROJ_EPS10	1.e-10
#define PROJ_FC1 1.
#define PROJ_FC2 .5
#define PROJ_FC3 .16666666666666666666
#define PROJ_FC4 .08333333333333333333
#define PROJ_FC5 .05
#define PROJ_FC6 .03333333333333333333
#define PROJ_FC7 .02380952380952380952
#define PROJ_FC8 .01785714285714285714

#define PROJ_PI			3.14159265358979323846
#define PROJ_SPI     3.14159265359
#define PROJ_HALFPI	1.5707963267948966
#define PROJ_TWOPI   6.2831853071795864769

// meridinal distance for ellipsoid and inverse
//	8th degree - accurate to < 1e-5 meters when used in conjuction
//		with typical major axis values.
//	Inverse determines phi to EPS (1e-11) radians, about 1e-6 seconds.
#define PROJ_C00 1.
#define PROJ_C02 .25
#define PROJ_C04 .046875
#define PROJ_C06 .01953125
#define PROJ_C08 .01068115234375
#define PROJ_C22 .75
#define PROJ_C44 .46875
#define PROJ_C46 .01302083333333333333
#define PROJ_C48 .00712076822916666666
#define PROJ_C66 .36458333333333333333
#define PROJ_C68 .00569661458333333333
#define PROJ_C88 .3076171875
#define PROJ_EPS 1e-11
#define PROJ_MAX_ITER 10
#define PROJ_EN_SIZE 5

inline double mlfn(double phi, double sphi, double cphi, double *en) {
	cphi *= sphi;
	sphi *= sphi;
	return(en[0] * phi - cphi * (en[1] + sphi*(en[2]
		+ sphi*(en[3] + sphi*en[4]))));
}

inline double inv_mlfn(double arg, double es, double *en) {
	double s, t, phi, k = 1./(1.-es);
	int i;

	phi = arg;
	for (i = PROJ_MAX_ITER; i ; --i) {
		s = sin(phi);
		t = 1. - es * s * s;
		phi -= t = (mlfn(phi, s, cos(phi), en) - arg) * (t * sqrt(t)) * k;
		if (fabs(t) < PROJ_EPS)
			return phi;
	}
	return phi;
}

inline double adjlon (double lon) {
		if (fabs(lon) <= PROJ_SPI) return( lon );
		lon += PROJ_PI;  //* adjust to 0..2pi rad
		lon -= PROJ_TWOPI * floor(lon / PROJ_TWOPI); // remove integral # of 'revolutions'
		lon -= PROJ_PI;  // adjust back to -pi..pi rad 
		return( lon );
}

struct TGK {
	double
		a,  // major axis or radius if es==0
		a_orig, // major axis before any +proj related adjustment
		es, // e ^ 2
		es_orig, // es before any +proj related adjustment
		e,  // eccentricity
		esp,
		en[PROJ_EN_SIZE],
		ml0,
		ra, // 1/A
		one_es, // 1 - e^2
		rone_es, // 1/one_es
		phi0, // central longitude, latitude
		k0,	// general scaling factor
		x0, y0,
		to_meter, fr_meter; // cartesian scaling
	TGK() {
	  // ïàðàìåòðû ýëëèïñîèäà
		a  = 6378245.0;
		ra = 1/a;
		es = 0.0066934216;

		double t;
		en[0] = PROJ_C00 - es * (PROJ_C02 + es * (PROJ_C04 + es * (PROJ_C06 + es * PROJ_C08)));
		en[1] = es * (PROJ_C22 - es * (PROJ_C04 + es * (PROJ_C06 + es * PROJ_C08)));
		en[2] = (t = es * es) * (PROJ_C44 - es * (PROJ_C46 + es * PROJ_C48));
		en[3] = (t *= es) * (PROJ_C66 - es * PROJ_C68);
		en[4] = t * es * PROJ_C88;

		fr_meter = 1;  to_meter = 1;
		x0 = 500000;
		k0 = 1;
		phi0 = 0.;
		ml0 = mlfn(phi0, sin(phi0), cos(phi0), en);
		esp = es / (1. - es);
	}
};
/*
inline short int bl2xy( double B, double L, double &x, double &y, const short &ZoneIndex ) {
	static TGK GK;
	double al, als, n, cosphi, sinphi, t;

	if( L < -PROJ_HALFPI || L > PROJ_HALFPI )	{
		// throw
		x = HUGE_VAL;
		y = HUGE_VAL;
	}

	short M;
	if( ZoneIndex == -1 ) M=(short)(L/0.10471975511965977461542144610932+1); else M=ZoneIndex;

	double lam0 = (M - 0.5) * PROJ_PI / 30.;
	L -= lam0;	// compute del L

	sinphi = sin(B); cosphi = cos(B);
	t = fabs(cosphi) > 1e-10 ? sinphi/cosphi : 0.;
	t *= t;
	al = cosphi * L;
	als = al * al;
	al /= sqrt(1. - GK.es * sinphi * sinphi);
	n = GK.esp * cosphi * cosphi;
	x = GK.k0 * al * (PROJ_FC1 +
		PROJ_FC3 * als * (1. - t + n +
		PROJ_FC5 * als * (5. + t * (t - 18.) + n * (14. - 58. * t)
		+ PROJ_FC7 * als * (61. + t * ( t * (179. - t) - 479. ) )
		)));
	y = GK.k0 * (mlfn(B, sinphi, cosphi, GK.en) - GK.ml0 +
		sinphi * al * L * PROJ_FC2 * ( 1. +
		PROJ_FC4 * als * (5. - t + n * (9. + 4. * n) +
		PROJ_FC6 * als * (61. + t * (t - 58.) + n * (270. - 330 * t)
		+ PROJ_FC8 * als * (1385. + t * ( t * (543. - t) - 3111.) )
		))));

	// adjust for major axis and easting/northings
	x = GK.fr_meter * (GK.a * x + GK.x0);
	y = GK.fr_meter * (GK.a * y + GK.y0);
	x += M * 1e6;
	std::swap( x, y );
	return M;
}

inline void xy2bl( double x, double y, double &B, double &L, const short &ZoneIndex ) {
	static TGK GK;
	double n, con, cosphi, d, ds, sinphi, t;

	std::swap( x, y );
	x /= 10.;  y /= 10.;

	unsigned short int NZ = (unsigned short int)(y/10000000L);
	if( ZoneIndex != -1 ) NZ = ZoneIndex; 

	double lam0 = (NZ- 0.5) * PROJ_PI / 30.;

	x -= NZ * 1e6;
	x = (x * GK.to_meter - GK.x0) * GK.ra; // descale and de-offset
	y = (y * GK.to_meter - GK.y0) * GK.ra;

	B = inv_mlfn(GK.ml0 + y / GK.k0, GK.es, GK.en);
	if (fabs(B) >= PROJ_HALFPI) {
		B = y < 0. ? -PROJ_HALFPI : PROJ_HALFPI;
		L = 0.;
	} else {
		sinphi = sin(B);
		cosphi = cos(B);
		t = fabs(cosphi) > 1e-10 ? sinphi/cosphi : 0.;
		n = GK.esp * cosphi * cosphi;
		con = 1. - GK.es * sinphi * sinphi;
		d = x * sqrt(con) / GK.k0;
		con *= t;
		t *= t;
		ds = d * d;
		B -= (con * ds / (1.-GK.es)) * PROJ_FC2 * (1. -
			ds * PROJ_FC4 * (5. + t * (3. - 9. *  n) + n * (1. - 4 * n) -
			ds * PROJ_FC6 * (61. + t * (90. - 252. * n +
				45. * t) + 46. * n
			 - ds * PROJ_FC8 * (1385. + t * (3633. + t * (4095. + 1574. * t)) )
			)));
		L = d*(PROJ_FC1 -
			ds*PROJ_FC3*( 1. + 2.*t + n -
			ds*PROJ_FC5*(5. + t*(28. + 24.*t + 8.*n) + 6.*n
			 - ds * PROJ_FC7 * (61. + t * (662. + t * (1320. + 720. * t)) )
		))) / cosphi;
	}
	L += lam0;
	L = adjlon( L );
} */

#define GlobeRadius	6378245	//Длина большой полуоси Земли

inline double GlobeDistance( const double &Lat1, const double &Lon1, const double &Lat2, const double &Lon2 )
{
	//{Дальность по сфере в метрах}
	double lat1 = DTR(Lat1), lat2 = DTR(Lat2), lon1 = DTR(Lon1), lon2 = DTR(Lon2), arg;

	arg = sin(lat1)*sin(lat2) + cos(lat1)*cos(lat2)*cos(lon2-lon1);
	if( arg < -1 ) arg = -1;
	if( arg >  1 ) arg =  1;

	return acos(arg)*GlobeRadius;
}

inline double GlobeAzimutRad( const double &Lat1, const double &Lon1, const double &Lat2, const double &Lon2 )
{
	long double t, f1 = DTR(Lat1), l1 = DTR(Lon1), f2 = DTR(Lat2), l2 = DTR(Lon2), res;
	//{Находим азимут в секундах}
	if( l2 == l1 )
	{
		if( f2 > f1 ) return 0;
		else return M_PI;
	}
	else
	{
		if( (sinl(l2-l1)) == 0 )
		{
			if( (f1+f2) >= 0 ) return 0;
			else return M_PI;
		}
		else
			if( fabs(cosl(f2)) < 0.000001 )
			{
				if( f2 > 0 ) return 0;
				else return M_PI;
			}
			else
			{
				t = ( cosl(f1)*sinl(f2)/cosl(f2) - sinl(f1)*cosl(l2-l1) ) / sinl(l2-l1);
				if( t != 0 )
				{
					t = atanl(1/t); res = t;
					if( ( ((l2-l1) > 0) && ((l2-l1) < M_PI) && (t < 0) ) ||
						( ((l2-l1) < 0) && ((l1-l2) < M_PI) && (t > 0) ) ||
						( ((l2-l1) > 0) && ((l2-l1) > M_PI) && (t > 0) ) ||
						( ((l2-l1) < 0) && ((l1-l2) > M_PI) && (t < 0) )) res = t + M_PI;
				}
				else
				{
					if( ((l2-l1) <= M_PI) && ((l2-l1) > 0) ) return M_PI_2;
					else res =- M_PI_2;
				}
			}
	}
	while( res < 0      ) res += M_2_PI;
	while( res > M_2_PI ) res -= M_2_PI;
	return res;
}

#endif
