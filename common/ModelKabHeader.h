#ifndef ModelKabHeaderH
#define ModelKabHeaderH
#include "ModelCommonHeader.h"
#include "ModelCocpitAdaptHeader.h"
#include "controller.h"
#pragma pack(push,1)


//typedef    int __stdcall (*TPaintMFI)(void *ABuf,DWORD ABufSize,bool ATVMode,HDC ADC,int ADeviceWidth,int ADeviceHeight,int ALeft,int ATop,int AWidth,int AHeight);
//typedef int __stdcall (*TPaintMFI)(void *ABuf,DWORD ABufSize,bool ATVMode,bool AThinFonts,HWND hwnd,HDC ADC,int ADeviceWidth,int ADeviceHeight,int ALeft,int ATop,int AWidth,int AHeight,int WinHeight);
// 07.08.2017 г.: Добавлен параметр "CockpitIndex" ("Индекс кабины", начиная с "0")
typedef int __stdcall (*TPaintMFI)(void *ABuf,DWORD ABufSize,bool ATVMode,bool AThinFonts,HWND hwnd,HDC ADC,int ADeviceWidth,int ADeviceHeight,int ALeft,int ATop,int AWidth,int AHeight,int WinHeight,int CockpitIndex);

//Режимы кабины и т д.
struct KAB_VARS{
	BYTE  cabMode:2; 				//режим работы кабины: 0-Монитор 1-Тест 2-Кабина
	BYTE  cabNum:1;					//0-1я кабина открыта 1-2я кабина открыта
	BYTE  bJoy  :1;
	BYTE  reserv:4;
};

//Подкинуть параметры насильно против течения
typedef struct HW_CTRLS_NASILNO_{
	BYTE bDo:1;
	BYTE tbl_flaps:2;
	BYTE tbl_gears:1;
	BYTE reserv:4;
} HW_CTRLS_NASILNO;



//структура состояния колпачков и контровки
typedef struct FIXERS{
	BYTE tbl_sduhardlink_case		:1;
	BYTE tbl_sdukshman_case			:1;
	BYTE tbl_condoff_case			:1;
	BYTE tbl_eng_fuelstop_lh_case	:1;
	BYTE tbl_eng_fuelstop_rh_case	:1;
	BYTE tbl_eng_airstart_lh_case	:1;
	BYTE tbl_eng_airstart_rh_case	:1;
	BYTE tbl_eng_sppoff_lh_case		:1;
	BYTE tbl_eng_sppoff_rh_case		:1;
	BYTE tbl_emergaboff_lh_case		:1;
	BYTE tbl_emergaboff_rh_case		:1;
	BYTE tbl_leading_edge_case		:1;
	BYTE tbl_fuel_drain_case		:1;
	BYTE tbl_sdu_case				:1;
	BYTE tbl_sdu2_test_case			:1;
	BYTE tbl_sdu1_test_case			:1;
	BYTE tbl_gen_ac_off_rh_case		:1;
	BYTE tbl_gen_ac_off_lh_case		:1;
	BYTE tbl_ltc_emerg_jet_case		:1;
	BYTE btn_sroerase_case			:1;
	BYTE tbl_srosos_case			:1;
	BYTE btn_pnk_off_case			:1;
	BYTE tbl_radio_silence_case     :1;
	BYTE reserv						:1;
} HW_FIXERS;




typedef struct frJoy{
	union {
	 struct {
		WORD rst_tet;
		WORD rst_gam;
		WORD rst_yaw;
		WORD rst_rud;
		WORD rst_rudd;
		WORD rst_brake_left;
		WORD rst_brake_right;
		WORD rst_ruskuhorz;
		WORD rst_ruskuvert;
		BYTE btn_russauofftrig:1;
		BYTE btn_rushorz:1;
		BYTE btn_russauoff:1;
		BYTE tbl_flaps:1;
		BYTE tbl_gears:1;
		BYTE btn_eng_start_lh:1;
		BYTE btn_eng_start_rh:1;
		BYTE btn_rudairbrake:1;
		BYTE btn_rudradio:1;
		BYTE btn_rusno:1;
		BYTE btn_rusbk:1;
		BYTE bJoy:1;
		BYTE nojoy:1;//явный запрет джойстика Run pars=nojoy
		BYTE btn_rusku:1;
		BYTE btn_rudmrk:1;
		BYTE btn_rudreset:1;
	 };BYTE ves[20];
	};
} FROMJOY;




//Настройки окна кабины
typedef struct scr_manual{
	union {
	 struct {
		WORD W_x;
		WORD W_y;
		WORD W_width;
		WORD W_height;
		BYTE W_state:2;//0-оконный режим 1-полноэкранный 2-свернутое
		BYTE bReadThis:1;//0-автоматический режим 1-ручной режим
		BYTE numMon:2;//номер монитора на котором открываться если таковой имеется счет с 0
		BYTE wOnTop:1;
		BYTE resrv:2;
	 };BYTE ves[9];
	};
} SCRN;


//Структура режима тарировок
typedef struct tarirovki{
	union {
	 struct {
		BYTE     Tarirovka           : 1;// Происходит процесс тарировки (Для виртуальной кабины [Транспорант ТАРИРОВКА])
		BYTE     TarirovkaNULL       : 1;// Происходит процесс тарировки нейтралей РУС и педалей(Для виртуальной кабины перейти на кадр [РУС и педали])
		BYTE     TarirovkaRUSkren    : 1;// Тарировка РУС по крену (Для виртуальной кабины перейти на кадр [РУС и педали])
		BYTE     TarirovkaRUStang    : 1;// Тарировка РУС по тангажу (Для виртуальной кабины перейти на кадр [РУС и педали])
		BYTE     TarirovkaPED        : 1;// Тарировка Педалей (Для виртуальной кабины  перейти на кадр [РУС и педали])
		BYTE     TarirovkaRUDstop    : 1;// Тарировка РУД СТОП (Для виртуальной кабины  перейти на кадр [Левый борт])
		BYTE     TarirovkaRUDmg      : 1;// Тарировка РУД МАЛЫЙ ГАЗ (Для виртуальной кабины  перейти на кадр [Левый борт])
		BYTE     TarirovkaRUDmax     : 1;// Тарировка РУД МАКСИМАЛ (Для виртуальной кабины  перейти на кадр [Левый борт])
		BYTE     TarirovkaRUDminfors : 1;// Тарировка РУД МИНИМАЛЬНЫЙ ФОРСАЖ (Для виртуальной кабины  перейти на кадр [Левый борт])
		BYTE     TarirovkaRUDmaxfors : 1;// Тарировка РУД МАКСИМАЛЬНЫЙ ФОРСАЖ (Для виртуальной кабины  перейти на кадр [Левый борт])
		BYTE     TarirovkaOff        : 1;// Процесс тарировки окончен(Для виртуальной кабины [Транспорант ТАРИРОВКА ЗАВЕРШЕНА])
		BYTE	 reserve 			 : 5;
	 };BYTE ves[2];
	};
} TTARIR;


struct TVsimBitmapILS
{
	int size;
	int w, h, bpp, cnt;
	int res[11];
	unsigned char data[8388608-sizeof(int)*16];
};

struct TO_KABINA
{
	union
	{
		struct
		{
			BYTE cmd:2;//4 команды
					//0-ожидание
					//1-выполнено
					//2-переключиться в режим кабины перейти в режим отладки
					//3-переключиться в режим монитора
			BYTE modelNum:2;
			BYTE bDebugMode:1;	//Режим Debug
			BYTE bDead:1;		//Флаг убийства кабины
			BYTE vcVisible:1;	//Признак видимости от РМИ
			BYTE reserv:1;		//
		};
		BYTE VC_Controls;
	};
	HW_CTRLS_NASILNO 	NASILNO;
	TTARIR TARIR;		//Структура режимов тарировок
	int LangNew; 		//Включить новый язык (номер языка)
	FROMJOY JOYSTR;		//Структура для джойстика
	TCocpitAdaptAnalog ANALOG;
	TCocpitAdaptBRK BRK;
	union
	{
		struct
		{
			unsigned int PowerARK  :  1; // Вкл. АРК-22
		};
		unsigned int SystemsPower;
	};
};

struct FROM_KABINA
{
	HW_FIXERS 			FIXERS;
	SCRN SCR;			//Структура настроек окна кабины
	bool cab_BlokMode;	//Режим блокировки кабины 1-блокировка
	int SWFbort;		//
	BYTE killItNow	:1;
	BYTE vcVisibled	:1;
	BYTE oncmd		:1;
	BYTE cabNum		:1;
	BYTE reserv		:4;
};


struct TModelKab{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
	TModelHeader ModelHeader; 		//Обязательный заголовок
	HARDWARE_CONTROLS1   CTRLS1;    //Контролы
	HARDWARE_CONTROLS2   CTRLS2;    //Контролы
	HARDWARE_INDICATORS1 INDIC1;  //Лампочки  
	HARDWARE_INDICATORS2 INDIC2;  //Лампочки	
	KAB_VARS vars;					//Режимы кабины и т д.
	int VCockpit_Visible;
};
#pragma pack(pop)
#endif
