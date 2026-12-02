#ifndef ModelLocatorHeaderH
#define ModelLocatorHeaderH

#include "ModelCommonHeader.h"

#define MaxPodvNum		10      // кол-во точек подвески
//#define MaxTargetNumExt 29 	// т.к. нулевая (первая) цель - это сам носитель
#define MaxTargetNumExt (30+2)	// максимальное число целей в тренажере (в модели целей) + 2 ложника
#define MAX_TARGET_NUM_SEI 10		// максимальное число целей на индикацию


#pragma pack(push,1)


typedef struct {
		unsigned int 	Presence	:1,
						CelVZone	:1,
						Svoi		:1,
						PomehaTip1	:1,
						PomehaTip2	:1,
						Vertolet	:1,
						TipB		:1,		// цель - Большая
						TipS		:1,		// цель - Средняя
						TipM		:1,		// цель - Малая
						PrPPS 		:1,
						PrZPS		:1,
						Line		:3,
						WidthCeli	:2,
						SbrosPoAzimuthu :1,
						PrCancelV	:1,
						PrCancelSvoi 	:1,
						SbrosPoUM	:1,
						SbrosPoD	:1,
						Reserve		:11;

	double Azimuth;
	double CornerPlace;
	double Distance;
	double Lat;
	double Lon;
	double H;
	double Psi;
//	double Tet;
//	double Gam;
	double V;
} target_str;

//ПАРАМЕТРЫ ДЛЯ РЕГИСТРАЦИИ В RANET (кроме меня никто не использует):
struct Reg_str {

  struct {
				unsigned int 	Interaction	:1,
								Air			:1,
								SvoiZahvat	:1,
								RLPKMode	:2,
								TransmitterMode :2,	// Состояние передатчика: 1-Высокое РЛС (вкл.), 2-Экв, 0-Откл
								SNP 		:2,  	// режим СНП (0= нет; 1= 1-целевое; 2= 2х целевое СНП)
								MrkZahvat	:1,
								Cancel		:1,
								Knupel		:1,
								ZoneReview  :2,
								MSAMode		:4,
								AP 			:1,
								APK			:1,
								AttackTargetMove :2, //состояние цели, стоящей на сопровождении(см.РМИ)
								Tracking 	:1,  //логический признак - режим сопровождение
								CutWeapon	:1,
								Reserve		:8;

			unsigned int KnupelX;
			unsigned int KnupelY;
			unsigned int Baza;
			int dH;
		 } brk;

  struct {
			short ZoneNum;
			double Lat;
			double Lon;
			double Hetal;
			float Habs;
			float Hrv;
			float Vist;
			float Vpr;
			float Psi;
			float PsiPriv;
			float Tetta;
			float Gamma;
			float alpha;
			float betta;
			float ny;  // Перегрузка верт.
			float nx;  // Перегрузка продольная
			float nz;  // Перегрузка боковая
			float wx;  // Угловая скорость относительно оси Х самолета (рад.сек)
			float wy;  // Угловая скорость относительно оси Y самолета (рад.сек)
			float wz;  // Угловая скорость относительно оси Z самолета (рад.сек)
			double Xt;
			double Yt;
			double Zt;
		 } plane;

  target_str TRG_ARR[MaxTargetNumExt-2];

  unsigned ForceAttackTargetNum; //номер атакуемой цели, задаваемый из RaNet
};

// ************************ слово информации о цели *********************************
typedef struct  {
  short	X;		// координата Х цели
  short	Y;		// координата Y цели
	union { struct
	{
  unsigned Show           :1;	// признак отрисовки цели
  unsigned Friend         :1;	// признак свой
  unsigned CelWidth       :2;	// ширина цели
  unsigned HindranceWidth :2;	// ширина помехи
	}; unsigned rk;};

   } TARGET_WORD ; // struct

// ************************ слово СЕИ 1 *********************************
typedef struct  {
  unsigned WordNumber  :8;  // номер слова
  unsigned RNP         :1;  // признак РНП
  unsigned spare1      :3;  //
  unsigned NS		   :1;  // режим НС (пушка, несинхронка), kon
  unsigned PrgDor	   :1;  // режим Прогноз-Дорожка, kon
  unsigned Gorka_up    :1;  // признак Горка вверх
  unsigned PPSpr       :1;  // признак ППС
  unsigned UPR         :1;  // признак УПР
  unsigned RL          :1;  // признак РЛ
  unsigned TP          :1;  // признак ТП
  unsigned AP          :1;  // признак АП
  unsigned Ataka       :1;  // признак Атака
  unsigned Friend      :1;  // признак Свой
  unsigned APK         :1;  // признак АПК
  unsigned Gorka_down  :1;  // признак Горка вниз
  unsigned KD          :1;  // признак КД
  unsigned Scale       :4;  // признак ППС
  unsigned OPTpr       :1;  // признак ОПТ
  unsigned ZPSpr       :1;  // признак ЗПС
  unsigned spare       :1;  //

   }SEI_WORD1; // struct


// ************************ слово СЕИ 2 *********************************
typedef struct  {
  unsigned WordNumber  :8;  // номер слова
  unsigned res_DrD     :1;  // признак пролета Дрмин для дальних ракет (при выборе) (ДрДальний для СУО) (удалено)
  unsigned DrS         :1;  // признак пролета Дрмин для средних ракет (при выборе) (ДрСредний для СУО)
  unsigned spare1      :2;  //
  unsigned Otvorot_l   :1;  // признак отворот налево
  unsigned Night       :1;  // признак ночь
  unsigned Otvorot_r   :1;  // признак отворот направо
  unsigned PR          :1;  // признак ПР
  unsigned StrCounter  :3;  // счетчик строк
  unsigned spare2      :3;  //
  unsigned Visokoe     :1;  // признак излучение
  unsigned RLSZaxvat   :1;  // признак захват РЛС
  unsigned OLSZaxvat   :1;  // признак захват ОЛС
  unsigned ZamerDal    :1;  // признак замер дальности
  unsigned BPSign      :1;  // признак символы БП
  unsigned RvvAe_Disable :1;// запрет применения РВВ-АЕ, kon
  unsigned spare3      :2;  //
  unsigned ShlemKrest  :1;  // признак Крест в режиме ШЛЕМ
  unsigned spare4      :1;  //

   }SEI_WORD2 ; // struct

//  - НИГДЕ НЕ ИСП.
//// ************************ слово разовых команд оружия *********************************
//typedef struct  {
//  unsigned WordNumber    :8;  // номер слова
//  unsigned PresencePoint :6;  // признак наличия на точке
//  unsigned ReadyPoint    :10; // готовность (ЗГ)
////  unsigned DminPassed	 :1;  // признак "Дтек < Дрмин" (для авт. смены оружия)
//  unsigned spare         :7;  //
//
//   }WEAPON_WORD ; // struct

// ************************ слово разовых команд 5 *********************************
typedef struct  {
  unsigned WordNumber  :8;  // номер слова
  unsigned PPSpr       :1;  // признак ППС
  unsigned ZPSpr       :1;  // признак ЗПС
  unsigned AVTpr       :1;  // признак АВТ
  unsigned SNP         :1;  // признак СНП
  unsigned Taktika     :1;  // признак тактика
  unsigned spare1      :2;  //
  unsigned CZLeft      :1;  // центр зоны влево
  unsigned CZRight     :1;  // центр зоны вправо
  unsigned spare2      :1;  //
  unsigned RL_TP_BB    :1;  // РЛ ТП ББ
  unsigned spare3      :2;  //
  unsigned LD          :1;  // признак ЛД
  unsigned DeltaH      :4;  // дельта Н  (НЕ ИСП.)
  unsigned SignDeltaH  :1;  // дельта Н знак (НЕ ИСП.)
  unsigned NTarget     :4;  // номер цели на сопровождении
  unsigned spare       :1;  //

   }DISCRETE_WORD5 ; // struct

// ************************ слово разовых команд индикации (лампочки пультов) *********************************
typedef struct  {
  unsigned WordNumber  :8;  // номер слова
  unsigned IndC1       :1;  // признак нажатия кнопки Ц1 пульта56
  unsigned IndC2       :1;  //
  unsigned IndC3       :1;  //
  unsigned IndC4       :1;  //
  unsigned IndC5       :1;  //
  unsigned IndC6       :1;  //
  unsigned IndC7       :1;  //
  unsigned IndC8       :1;  //
  unsigned IndC9       :1;  //
  unsigned IndC10      :1;  //
  unsigned IndIstr1    :1;  // признак нажатия кнопки ИСТРЕБИТЕЛЬ1 пульта56
  unsigned IndIstr2    :1;  //
  unsigned IndIstr3    :1;  //
  unsigned IndIstr4    :1;  //
  unsigned IndIstrGr   :1;  //
  unsigned IndVvod     :1;  // признак нажатия кнопки ВВОД пульта56
  unsigned IndSbros    :1;  // признак нажатия кнопки СБРОС пульта56
  unsigned spare       :3;  //
  unsigned CZ_Left     :1;  // центр зоны влево
  unsigned CZ_Center   :1;  // центр зоны прямо
  unsigned CZ_Right    :1;  // центр зоны вправо
  unsigned spare2      :1;  //

   }DISCRETE_WORD_INDICAT ; // struct


// ************************ слово тактики  *********************************
typedef struct  {
  float Azimuth;	// азимут цели
  float	Distance;	// дальность
  float Speed;	// скорость цели
  float Height;	// высота цели
  float	Kurs;	// курс цели
  char	NSNP;	// номер в массиве СНП
   union { struct
   {
  unsigned Show	:1;	// признак отрисовки
  unsigned A1	:1;  // цель назначена на атаку СНП
  unsigned A2	:1;  // цель назначена на атаку летчиком
  unsigned Friend	:1;  // признак свой
  unsigned HindranceWidth  :2;  // ширина помехи
  unsigned RO	:2;  // положение в ряду опасности
   }; unsigned rk;};

   }TACTICS_TARGET; // struct

// ************************ структура данных *********************************
typedef struct  {
  short	Strob_X;	// координата Х строба
  short	Strob_Y;	// координата Y строба
  char	Strob_Show;	// признак отрисовки
  short StrobSize_X;// размер строба по X
  short StrobSize_Y;// размер строба по Y
  // координаты зоны обзора, азимут
  short	ZoneAz_Left;	// координата X лев
  short	ZoneAz_Right;	// координата X прав
  char	ZoneAz_Show;	// признак отрисовки
  // координата зоны обзора, угол места
  short ZoneUm_Y;	// координата Y
  char	ZoneUm_Show;	// признак отрисовки
  TARGET_WORD	TargetWord[MAX_TARGET_NUM_SEI]; // слово информации о цели 1-10
  short	Peleng_X;	// координата X пеленга
  short	Peleng_Y;	// координата Y пеленга
  char	Peleng_Show;// признак отрисовки
  // координаты прицельного кольца
  short	Ring_X;		// координата X кольца
  short	Ring_Y;		// координата Y кольца
  char	Ring_Show;	// признак отрисовки
  float	TargetDistance;		// дальность до цели, м
  int	TargetDistance_Y;	// дальность до цели, коорд. ИЛСа
  char	TargetDistance_Show;// признак отрисовки
  short	DistanceZRPMax1_Y;		// дальность ДрМакс1, м
  char	DistanceZRPMax1_Show;	// признак отрисовки
  short	DistanceZRPMax2_Y;		// дальность ДрМакс2, м
  char	DistanceZRPMax2_Show;	// признак отрисовки
  short	DistanceZRPMin_Y;		// дальность ДрМин, м
  char	DistanceZRPMin_Show;	// признак отрисовки
  float DRUD;	// Друд, м
  short Hzad;		// Нзад, м
  short Vzad;		// Vзад, м
  // информация о ракурсе
  int	Racurs_Size;	// величина ракурса, км/ч (0-2000)
  int	Racurs_Angle;	// угол ракурса, градус (0-360)
  char	Racurs_Show;	// признак отрисовки ракурса
  short	Krest_X;	// координата X перекрестья
  short	Krest_Y;	// координата Y перекрестья
  char	Krest_Show;	// признак отрисовки перекрестья
  short	Tpol;	// полетное время ракеты
  short	Vsbl;	// скорость сближения, м/с
  SEI_WORD1		SeiWord1;	// слово СЕИ 1 (РК1)
  SEI_WORD2		SeiWord2;	// слово СЕИ 2 (РК2)
//  WEAPON_WORD	WeaponWord;	// слово разовых команд оружия (РК3)   - НИГДЕ НЕ ИСП.
  DISCRETE_WORD5 RK5;		// слово разовых команд 5 (РК5)
  TACTICS_TARGET TaktikaTarget[MAX_TARGET_NUM_SEI];// цель на тактике 1-10
  short	MetkaOtkl_X;	// координата X метки отклонения
  short	MetkaOtkl_Y;	// координата Y метки отклонения
  char	MetkaOtkl_Show;	// признак отрисовки
  DISCRETE_WORD_INDICAT Indicat;// слово разовых команд индикации (лампочки пультов)

   } ILS_OUT; // данные для индикации


// Данные для формирования РадиоЛокационного Изображения в реж. Воздух-Поверхность
struct TRLI_Info {
	union {
		struct {     //
		  unsigned Draw:1;		// признак вывода РЛИ (если 0 - то черный экран) ?
		  unsigned Refresh:1;	// Обновить (нарисовать) картинку РЛИ (по появлению 1)
		  unsigned Invert:1;	// Инверсия изображения
		  unsigned SK:1;		// Система координат для рисования РЛИ: 0 - сектор, 1 - Азимут-Дальность
		  unsigned WaitFrame:1;	// "Смена режима. Ждем кадр"
		  unsigned ShowGraticule:1;	// рисовать масштабную сетку
		  //unsigned reserve:10;
		};
		unsigned rk1;
	};
	double Dmin, Dmax;	// дальности горизонтальные, м
	double Eg_l, Eg_r;	// лев. и пр. граница РЛИ (от Севера), рад

	double ResolD;	// разрешение локатора по дальности, м  3385
	double ResolAz;	// разрешение локатора по азимуту, рад  3393
	char Scale;		// масштабный коэффициент увеличения РЛИ на экране МФИ (1,2,4)   3401
	char Contrast;	// контрастность изображения (0-3, 3 - максимальный)             3402

	int Reserve[10];
};


struct TOUT_MODEL_LOCATOR {
	//Данные модели
//	MODEL_IPV model_ipv; 		//структура отрисовки (ils913ipv.h)

	bool ZG[MaxPodvNum]; 		//захват головы
	bool DR; 					//признак - выбранная ракета в зоне разрешенных пусков
	bool OtkazRLS; 			//признак отказа РЛС для системы ЭКРАН
	unsigned AttackTargetNum; //номер атакуемой цели

	struct Reg_str Reg;

	union {
		struct {
		  unsigned NO_fire:1;	// для пушки (НО) - признак разрешения стрельбы для звукового сигнала летчику
		  unsigned ZaprosSGO:1;	// включение табло "Запрос" -Гос.Опознавание для обнаруженных целей
		  unsigned ShlemRabota:1;    // Шлем в режиме работа (для визуализации)
		  unsigned ind_ShlemRing:1;  // рисовать кольцо для реж. Шлем
		  unsigned ind_ShlemKrest:1; // рисовать крест для реж. Шлем
		  unsigned RlsNotReady:1;	// РЛС нет готов. - 3х минутная задержка РЛС после вкл-я питания
		  unsigned NOP:1;			// Команда НОП в СУО (модель СУВ) (для мигания ПР, пуска при ЗГ без Др и т.д.)
		  unsigned Debug:1;			// Отладочный режим (блокировка ИЗЛ РЛ по ШВ + 3х минутная задержка + ..?)
		  //unsigned reserve:26;
		};
		unsigned rk1;
	};

	// +++ перенесено из Сирии:
	union{
		unsigned ArincMFI[50]; // 3237 выходные данные для модели МФИ (линия М19)
		struct{
		unsigned 	mfi040, mfi045, mfi046, mfi047, mfi050, mfi051, mfi052, mfi053, mfi055, mfi056,
					mfi057, mfi060, mfi065, mfi066, mfi067, mfi070, mfi071, mfi072, mfi073, mfi074,
					mfi075, mfi076, mfi273, mfi330, mfi332, mfi336,
					mfi100, mfi101, mfi102, mfi103, mfi104, mfi105, mfi106, mfi107, mfi110, mfi111,
					mfi112, mfi113, mfi114, mfi115, mfi116, mfi117, mfi120, mfi121, mfi122, mfi123,
					mfi124; };  // резерв - 3 слова
	};

	struct TRLI_Info rli;

	// Геогр. координаты цели для ракеты Х-31А
	double Fi_trg, Lam_trg;
	char Tpol;				// время полета ракеты до цели ???
	// --- перенесено из Сирии

	long reserv[20];

	ILS_OUT ils;
};


//Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (ModelCommonHeader.h)
struct TModelLocator{
  TModelHeader ModelHeader; //Обязательный заголовок
  //ВЫХОДНЫЕ ПАРАМЕТРЫ:
  TOUT_MODEL_LOCATOR Out; // с 62
};

#pragma pack(pop)
#endif
