//-----------------------------------------------------------------------------
#ifndef RmpGenH
#define RmpGenH
#include "ModelCommonHeader.h"
#include <stdlib.h>
//!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
//!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// В опциях проекта (Project -> Options -> C++ Compiler -> Paths and Defines)
// в поле "Conditional defines (-D)" ДОЛЖНА быть включена строка вида:
// RMP_MODEL_NAME=ModelXXX;RMP_MODEL_INDEX=MODEL_INDEX_XXX;RMP_MODEL_PREFIX=XXX_
//
// В проекте ДОЛЖНА присутствовать функция вида:
// void RegParam( void );
//
// Для записи rmp файла НЕОБХОДИМО вызвать функцию  RmpGen().
//!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
//!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
//#define RMP_MODEL_NAME	ModelSUV
//#define RMP_MODEL_INDEX	MODEL_INDEX_SUV
//#define RMP_MODEL_PREFIX	SUV_
#define DefToString0(s) #s
#define DefToString1(s) DefToString0(s)
#define MY_MODEL_NAME() RMP_MODEL_NAME
#define HEADER_NAME 	DefToString1(MY_MODEL_NAME()Header.h)
#define OUTPUT_NAME  	DefToString1(MY_MODEL_NAME().rmp)
#define TYPE_NAME0(n)	T##n
#define TYPE_NAME1(n)	TYPE_NAME0(n)
#define RMP_DATA_NAME   TYPE_NAME1(MY_MODEL_NAME())
//-----------------------------------------------------------------------------
#include HEADER_NAME
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
int RmpGen( void );  			// Вызывается для записи rmp файла
int RmpGen( char *param );		// Вызывается для записи rmp файла с параметрами запуска
void RegParam( void );      	// Должна присутствовать гдето в проекте
//-----------------------------------------------------------------------------
extern class  RMP_ModelPar_t    *P_RMP_ModelPar;
extern struct RMP_DATA_NAME 	*RMP_Data;
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
#define NAME_LENGTH		100
#define FORMAT_LENGTH   100
//-----------------------------------------------------------------------------
void RMP_RegBitField( int base, int off, int Length, char *label, char *id, char *format );
void RMP_RegStr( void *data, int Length, char *label, char *id );
//-----------------------------------------------------------------------------
enum TypesT {
	T_BITFIELD, T_UCHAR, T_CHAR, T_STRING,
	T_USHORT, T_SHORT, T_ULONG, T_LONG, T_ULONGLONG, T_LONGLONG,
	T_FLOAT, T_DOUBLE, T_LONGDOUBLE, ENDTYPES,
	};
typedef union {
	char	*pc;
	int		xxx;
	} P_ID;
typedef union {
	char	str[1];
	int		xxx;
	} P_Name;
typedef union {
	char	str[1];
	int		xxx;
	} P_Format;
typedef union {
	char	str[1];
	int		xxx;
	} P_Unit;
//-----------------------------------------------------------------------------
class RMP_ModelPar_t {

  private :
	TypesT      Type;
	size_t		Offset;
	int			BfOff, BfLen;
	char        Name[NAME_LENGTH];
	char        Format[FORMAT_LENGTH];
	double      OutK;
	void        Init( void*, P_ID*, P_Name*, P_Format*, P_Unit*, void* ); // переменная,  идентификатор, название, фотмат, единици измерения

  public :
	// переменная, идентификатор (, название, фотмат, единици измерения )
	RMP_ModelPar_t( bool *d, 				P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_CHAR;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( unsigned char *d, 		P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_UCHAR;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( char *d, 				P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_CHAR;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( unsigned short *d, 		P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_USHORT;  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( short *d, 				P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_SHORT;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( unsigned int *d, 		P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_ULONG;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( int *d, 				P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_LONG;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( unsigned long *d, 		P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_ULONG;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( long *d, 			   	P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_LONG;	  	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( unsigned long long *d, 	P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_ULONGLONG;	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( long long *d, 			P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_LONGLONG;	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( float *d, 				P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_FLOAT;		Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( double *d, 				P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_DOUBLE;	Init( d, n, l, f, u, PlayValue ); }
	RMP_ModelPar_t( long double *d, 		P_Name *l, P_ID *n = NULL, P_Format *f = NULL, P_Unit *u = NULL, void *PlayValue = NULL ) { Type = T_LONGDOUBLE;Init( d, n, l, f, u, PlayValue ); }
	// Битовое поле
	RMP_ModelPar_t( void *d, int Off, int Length, P_Name *l, P_ID *n = NULL, void *V=NULL );
	};
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
#define Calc_BF_Offset( d )													\
	  struct RMP_DATA_NAME 	MData;                          		        \
	  int					i = 0, j = 0;									\
	  char 					*pc = (char*)&MData, c = 1;                     \
	  memset( &MData, 0, sizeof(MData) );                            		\
	  MData.##d = 1; while ( !pc[i] ) i++;									\
	  while ( !(pc[i] & c) ) j++, c = c<<1;
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// Переменная в ModelHeader, Описание
#define REG_Head( d, n ) P_RMP_ModelPar = new RMP_ModelPar_t( &(RMP_Data->ModelHeader.d), (P_Name*)n, (P_ID*)#d ); delete(P_RMP_ModelPar);
#define REG_HeadV( d, n, v ) P_RMP_ModelPar = new RMP_ModelPar_t( &(RMP_Data->ModelHeader.d), (P_Name*)n, (P_ID*)#d, NULL, NULL, v ); delete(P_RMP_ModelPar);
//------------------------  Обычные переменные  -------------------------------
// Переменная, Описание
#define REG( d, n ) P_RMP_ModelPar = new RMP_ModelPar_t( &(RMP_Data->d), (P_Name*)n, (P_ID*)#d ); delete(P_RMP_ModelPar);
// Переменная, Описание, Формат
#define REG_F( d, n, f ) P_RMP_ModelPar = new RMP_ModelPar_t( &(RMP_Data->d), (P_Name*)n, (P_ID*)#d, (P_Format*)f ); delete(P_RMP_ModelPar);
#define REG_F_DWORD( d, n, f ) P_RMP_ModelPar = new RMP_ModelPar_t( (unsigned long*)&(RMP_Data->d), (P_Name*)n, (P_ID*)#d, (P_Format*)f ); delete(P_RMP_ModelPar);
// Переменная, Описание, Единица измерения
#define REG_U( d, n, u ) P_RMP_ModelPar = new RMP_ModelPar_t( &(RMP_Data->d), (P_Name*)n, (P_ID*)#d, (P_Format*)NULL, (P_Unit*)u ); delete(P_RMP_ModelPar);
// Переменная, Описание, Формат, Единица измерения
#define REG_FU( d, n, f, u ) P_RMP_ModelPar = new RMP_ModelPar_t( &(RMP_Data->d), (P_Name*)n, (P_ID*)#d, (P_Format*)f, (P_Unit*)u ); delete(P_RMP_ModelPar);
//------------------------     Битовые поля     -------------------------------
// Базовый адрес, Смещение от базового адреса, Длинна поля, Описание
#define REG_Bits( d, off, l, n ) P_RMP_ModelPar = new RMP_ModelPar_t( (void*)&(RMP_Data->d), off, l, (P_Name*)n, (P_ID*)#d ); delete(P_RMP_ModelPar);
// Базовый адрес, Смещение от базового адреса, Длинна поля, Описание (без вывода ID базового адреса)
#define REG_Bits0( d, off, l, n ) P_RMP_ModelPar = new RMP_ModelPar_t( (void*)&(RMP_Data->d), off, l, (P_Name*)n ); delete(P_RMP_ModelPar);
// Имя, Длинна поля
#define REG_BitField0( d, l ) {	Calc_BF_Offset( d ); RMP_RegBitField( i, j, l, #d, NULL, NULL ); }
// Имя, Длинна поля, Описание
#define REG_BitField( d, l, n ) { Calc_BF_Offset( d ); RMP_RegBitField( i, j, l, n, #d, NULL ); }
// Имя, Длинна поля, Описание, Формат
#define REG_BitField_F( d, l, n, f ) { Calc_BF_Offset( d ); RMP_RegBitField( i, j, l, n, #d, f ); }
//------------------------       Строки         -------------------------------
// Имя (идентификатор массива), Длинна строки, Описание
#define REG_Str( d, l, n ) RMP_RegStr( &(RMP_Data->d), l, n, #d );
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
#endif
