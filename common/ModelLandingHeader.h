/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelLandingHeader.h                                                  |
| Copyright (c) Russian Avionics, 2006                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************|
| Equipment model example                                                      |
|******************************************************************************/

#ifndef ModelLandingHeaderH
#define ModelLandingHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push,1)

struct TModelLanding{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
  double RMK_Eps; // Эпсилон курсового маяка    [-100 ... 100] // 62
  double RMG_Eps; // Эпсилон глиссадного маяка  [-100 ... 100] // 70
  double RMG_Rng; // Дальность до глиссадного маяка [ км ]     // 78
  bool RMK_True;											   // 86
  bool RMG_True;                                               // 87
  bool CHKK_Found; // признак того, что ЧКК есть в базе        // 88

  float GlissAngle; // Угол глиссады текущего аэродрома        // 89

  int    RW_Num; // Номер аэродрома, в зоне которого находится самолет // 93

  float RW_Crs;	// Курс захода на посадку                      // 97

  short CHKK;                                                  // 101

  bool Inv_Crs;		// Признак истинности курса				 // 103

  double RMG_Lat; // Широта  глиссадного маяка                 // 104
  double RMG_Lon; // Долгота глиссадного маяка                 // 112
  float  RMG_H;	  // Высота  глиссадного маяка                 // 120
  double RMK_Lat; // Широта  курсового маяка                   // 124
  double RMK_Lon; // Долгота курсового маяка                   // 132
  float  RMK_H;	  // Высота  курсового маяка                   // 140

  bool Init;                                                   // 144
  bool BaseReq;                                                // 145

  bool Rng200;	// 0 = Range > 200, 1 = Range <= 200; //       // 146

  float RMK_Bias;                                              // 147
  float RMG_Bias;                                              // 151
  bool	RMG_RTrue;											   // 155	
};
#pragma pack(pop)
#endif                                     
