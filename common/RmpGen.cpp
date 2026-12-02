//-----------------------------------------------------------------------------
#pragma hdrstop
#include "RmpGen.h"
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
#include <stdio.h>
#include <string.h>
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
class RMP_ModelPar_t 	*P_RMP_ModelPar;
struct RMP_DATA_NAME 	*RMP_Data = NULL;
//-----------------------------------------------------------------------------
static char *TypesString[ENDTYPES] = {
	"Bit field", "Unsigned char", "Char", "String",
	"Unsigned short integer", "Short integer",
	"DWORD", "Integer", "Int64", "Int64",
	"Float", "Double", "Long double",
	};
static int          		InitCnt = 0;
static FILE					*OutF;
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// Убрать недопустимые символы ( .[] ) из идентификатора параметра (id)
#define VERIFY_ID() { \
  char *pc; \
  pc = (char*)id; while ( *pc != 0 ) { if ( *pc == '[' || *pc == ']' || *pc == '.' ) *pc = '_'; pc++; } if ( *(pc-1) == '_' ) *(pc-1) = 0; \
  }
// Заменить символ ';' на запятую из названия параметра (Name).
#define VERIFY_NAME() { \
  char *pc; \
  pc = (char*)label; while ( *pc != 0 ) { if ( *pc == ';' ) *pc = ','; pc++; } \
  }

RMP_ModelPar_t::RMP_ModelPar_t( void *data, int Off, int Length, P_Name *label, P_ID *id, void *V ) {
  InitCnt++;
  VERIFY_ID();
  VERIFY_NAME()
  Type = T_BITFIELD;
  fprintf( OutF, "%s;%s%s;%s;%d;%d;%d;0;0;;%s;\n",
		   TypesString[Type], DefToString1(RMP_MODEL_PREFIX), (id == NULL ? "\0" : (char*)id),
		   (char*)label, ((char*)(data)-(char*)(RMP_Data)) + Off/8,
		   Off%8, Length,"#0" );
  }
//-----------------------------------------------------------------------------
void RMP_RegBitField( int base, int off, int Length, char *label, char *id, char *format ) {
  InitCnt++;
  VERIFY_ID();
  VERIFY_NAME()
  fprintf( OutF, "%s;%s%s;%s;%d;%d;%d;0;0;;%s;\n",
		   TypesString[T_BITFIELD], DefToString1(RMP_MODEL_PREFIX), (id == NULL ? "\0" : id), (label == NULL ? "\0" : label),
		   base, off, Length, (format == NULL ? "#0" : format) );
  }
//-----------------------------------------------------------------------------
void RMP_RegStr( void *data, int Length, char *label, char *id ) {
  InitCnt++;
  VERIFY_ID();
  VERIFY_NAME()
  fprintf( OutF, "%s;%s%s;%s;%d;0;%d;0;0;;[None];\n",
		   TypesString[T_STRING], DefToString1(RMP_MODEL_PREFIX), (id == NULL ? "\0" : id), (label == NULL ? "\0" : label),
		   ((char*)(data)-(char*)(RMP_Data)), Length );
  }
//-----------------------------------------------------------------------------
void RMP_ModelPar_t::Init( void *data, P_ID *id, P_Name *label, P_Format *format, P_Unit *u, void *PlayVal ) {
  InitCnt++;
  VERIFY_ID();
  VERIFY_NAME()
  fprintf( OutF, "%s;%s%s;%s;%d;0;0;0;0;%s;%s;;",
		   TypesString[Type], DefToString1(RMP_MODEL_PREFIX), (id == NULL ? "\0" : (char*)id), (char*)label,
		   ((char*)(data)-(char*)(RMP_Data)), (u == NULL ? "\0" : (char*)u),
		   (format == NULL ? (Type<T_FLOAT ? "#0" : "#0.00000") : (char*)format) );
  if ( PlayVal==NULL ) { fprintf( OutF, "NAN;ADD\n" ); return; }
  switch ( Type ) {
	case T_UCHAR : fprintf( OutF, "%d;ADD\n", (int)(*((unsigned char*)PlayVal)) ); break;
	case T_CHAR : fprintf( OutF, "%d;ADD\n", (int)(*((char*)PlayVal)) ); break;
	case T_USHORT : fprintf( OutF, "%d;ADD\n", *((unsigned short*)PlayVal) ); break;
	case T_SHORT : fprintf( OutF, "%d;ADD\n", *((short*)PlayVal) ); break;
	case T_ULONG : fprintf( OutF, "%d;ADD\n", *((unsigned int*)PlayVal) ); break;
	case T_LONG : fprintf( OutF, "%d;ADD\n", *((int*)PlayVal) ); break;
	case T_ULONGLONG : fprintf( OutF, "%ld;ADD\n", *((unsigned long*)PlayVal) ); break;
	case T_LONGLONG : fprintf( OutF, "%ld;ADD\n", *((long*)PlayVal) ); break;
	case T_FLOAT : fprintf( OutF, "%g;ADD\n", *((float*)PlayVal) ); break;
	case T_DOUBLE : fprintf( OutF, "%g;ADD\n", *((double*)PlayVal) ); break;
	case T_LONGDOUBLE : fprintf( OutF, "%lg;ADD\n", *((long double*)PlayVal) ); break;
	default : fprintf( OutF, "NAN;ADD\n" ); break;
	}
  }
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
static int rmpgen( char *param ) {
	OutF = fopen( OUTPUT_NAME, "w" );
	if ( OutF == NULL ) {
		printf( "ParamReg : Unable open file %s : %s", OUTPUT_NAME, strerror(errno) );
		fclose( OutF );
		return -1;
		}
	if ( param == NULL ) fprintf( OutF, "Run parameters=\n" ); else fprintf( OutF, "Run parameters=%s\n", param );
	fprintf( OutF, "Model index=%d\n", RMP_MODEL_INDEX );
	fprintf( OutF, "//ValueType;ParamID;Name;ByteOffset;BitOffset;BitStrLength;HiBit;Weight;Dimension;ValueFormat;Freq;PlayValue;CodeType\n" );
	RegParam(  );
	printf( "\nOutput name : %s, initialised %d parameters\n\n", OUTPUT_NAME, InitCnt );
	fclose( OutF );
	return 0;
  }
//-----------------------------------------------------------------------------
int RmpGen( void ) { rmpgen( NULL ); }
//-----------------------------------------------------------------------------
int RmpGen( char *param ) { rmpgen( param ); }
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
