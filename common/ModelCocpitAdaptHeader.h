#ifndef ModelCocpitAdaptHeaderH
#define ModelCocpitAdaptHeaderH

#include "ModelCommonHeader.h"
#include "controller.h"
#include "privod.h"
#pragma pack(push,1)

#define TARIROVKA_MASK				   0xFF0000FF
#define TARIROVKA_TRANSPORANT_MASK	   0xFF0001FF

struct TCocpitAdaptRK
{
//offset 1206
	  union{
	   struct{
		DWORD	  TarirIsVisible 	  : 1;// Форма тарировок видима
		DWORD	  LampCheckIsVisible  : 1;// Форма контроля ламп видима
		DWORD	  MKSEthernetEnabled  : 1;// Состояние инф. обмена с МКС
		DWORD	  MKSADCDACEnabled 	  : 1;// Состояние обмена с платой АЦП, ЦАП.
		DWORD	  MKSArincEnabled 	  : 1;// Состояние обмена с платой ARINC-429.
		DWORD	  MKSRSEnabled 		  : 1;// Состояние обмена с платой RS-232.
		DWORD     reserve1            : 2;
//------------------------------------------------------------------------------
		DWORD     Tarirovka           : 1;// Происходит процесс тарировки (Для виртуальной кабины [Транспорант ТАРИРОВКА])
		DWORD     TarirovkaNULL       : 1;// Происходит процесс тарировки нейтралей РУС и педалей(Для виртуальной кабины перейти на кадр [РУС и педали])
		DWORD     TarirovkaRUSkren    : 1;// Тарировка РУС по крену (Для виртуальной кабины перейти на кадр [РУС и педали])
		DWORD     TarirovkaRUStang    : 1;// Тарировка РУС по тангажу (Для виртуальной кабины перейти на кадр [РУС и педали])
		DWORD     TarirovkaPED        : 1;// Тарировка Педалей (Для виртуальной кабины  перейти на кадр [РУС и педали])
		DWORD     TarirovkaRUDstop    : 1;// Тарировка РУД СТОП (Для виртуальной кабины  перейти на кадр [Левый борт])
		DWORD     TarirovkaRUDmg      : 1;// Тарировка РУД МАЛЫЙ ГАЗ (Для виртуальной кабины  перейти на кадр [Левый борт])
		DWORD     TarirovkaRUDmax     : 1;// Тарировка РУД МАКСИМАЛ (Для виртуальной кабины  перейти на кадр [Левый борт])
		DWORD     TarirovkaRUDminfors : 1;// Тарировка РУД МИНИМАЛЬНЫЙ ФОРСАЖ (Для виртуальной кабины  перейти на кадр [Левый борт])
		DWORD     TarirovkaRUDmaxfors : 1;// Тарировка РУД МАКСИМАЛЬНЫЙ ФОРСАЖ (Для виртуальной кабины  перейти на кадр [Левый борт])
		DWORD     TarirovkaOff        : 1;// Процесс тарировки окончен(Для виртуальной кабины [Транспорант ТАРИРОВКА ЗАВЕРШЕНА])
		DWORD     reserve2            : 5;
//------------------------------------------------------------------------------
		DWORD     reserve3            : 8;
	   };
	   DWORD	  rk;
	  };
//offset 1210
};

#define MAX_CHANNEL_ADC		64
#define MAX_CHANNEL_DAC		8

struct TCocpitAdaptAnalog{		// Не передаю по сети RaNet
  float In[MAX_CHANNEL_ADC]; 	// Каналы АЦП : вольты
  float Out[MAX_CHANNEL_DAC];   // Каналы ЦАП : вольты
  TCocpitAdaptAnalog(){memset((void *)&In,0,sizeof(In));memset((void *)&Out,0,sizeof(Out));};  
};

#define MAX_ARINC_CHANNEL_IN    14
#define MAX_ARINC_CHANNEL_OUT	8
#define MAX_ARINC_WORD_CHANNEL	9

struct TCocpitAdaptBRK{
  struct {
	DWORD data[MAX_ARINC_WORD_CHANNEL];
  }in[MAX_ARINC_CHANNEL_IN];
  struct {
	DWORD data[MAX_ARINC_WORD_CHANNEL];
  }out[MAX_ARINC_CHANNEL_OUT];
  TCocpitAdaptBRK(){memset((void *)&in,0,sizeof(in));memset((void *)&out,0,sizeof(out));};
};

struct TModelCocpitAdapt{
  TModelHeader ModelHeader;
  //Данные модели
//offset 62  
  HARDWARE_CONTROLS1 	 control1;// См. "controller.h"
//offset 287
  HARDWARE_CONTROLS2 	 control2;// См. "controller.h"
//offset 452
  HARDWARE_INDICATORS1   indic1;	// См. "controller.h"
//offset 872
  HARDWARE_INDICATORS2   indic2;	// См. "controller.h"
//offset 1254
  TCocpitAdaptRK		 rk;
//offset 1258
  PRIV_Data_t			 priv;	// См. "privod.h"
//offset 1398
  TCocpitAdaptBRK 		 brk;  	// Не передаю по сети RaNet
//offset 2190
  TCocpitAdaptAnalog     analog; // Не передаю по сети RaNet
//offset 2478
};

typedef TModelCocpitAdapt TModelCockpitAdapt;
//---------------------------------------------------------------------------

#pragma pack(pop)
#endif
