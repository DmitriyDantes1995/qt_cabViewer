/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelMFIHeader.h                                                  |
| Copyright (c) Russian Avionics, 2017                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************/
#ifndef ModelMFIHeaderH
#define ModelMFIHeaderH

#include "ModelCommonHeader.h"
#pragma pack(push, 1)

struct TModelMFI {
  TModelHeader ModelHeader;          //Обязательный заголовок
  //Адреса 001,054,060,061,062,076,200,201,202,203,204,206,207,210,211,212,214,215,216,220,222,225,300,320,351,352,355,375,377
  unsigned int Arinc[29];            //Выходной канал ARINC
  union {
    struct {
      unsigned char TVMode  :1;      //Режим ТВ работы индикатора
      unsigned char TKTMode :1;      //Режим ТКТ
    };
    unsigned char Flags;
  };
  unsigned       int GraphBufSize;   //Размер графического буфера ускорителя
  unsigned short int GraphBuffer[1]; //Графический буфер ускорителя длиной GraphBufSize байт
};

#pragma pack(pop)
#endif
