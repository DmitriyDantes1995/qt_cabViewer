#ifndef WeaponH
#define WeaponH

#pragma pack( push, 1 )		// Выравнивание полей структур должно быть на 1 байт
//---------------------------------------------------------------------------

#define WC_R73		0x29 // Р-73
#define WC_R73U		0x2D // Р-73У
#define WC_RVVAE	0x24 // РВВ-АЕ
#define WC_R27T		0x25 // Р-27Т
#define WC_R27R		0x2E // Р-27Р
#define WC_R27P		0x2F // Р-27П
#define WC_R27ET	0x35 // Р-27ЭТ
#define WC_R27ER	0x3E // Р-27ЭР
#define WC_R27EP	0x3F // Р-27ЭП
#define WC_R60M		0x2A // Р-60М
#define WC_R60		0x1B // Р-60
#define WC_X29L		0x30 // Х-29Л
#define WC_X29T		0x38 // Х-29Т
#define WC_X29TD	0x3A // Х-29ТД
#define WC_X31P		0x21 // Х-31П
#define WC_X31A		0x34 // Х-31А
#define WC_X25ML	0x31 // Х-25МЛ
#define WC_X59M		0x22 // Х-59М
#define WC_KAB500T	0x0B // КАБ-500Т
#define WC_KAB500L	0x0D // КАБ-500Л
#define WC_S25		0x02 // С-25
#define WC_S25L		0x32 // С-25Л
#define WC_S8		0x04 // С-8
#define WC_S13		0x07 // С-13
#define WC_S24		0x01 // С-24
#define WC_S5		0x03 // С-8
#define WC_AB		0x08 // АБ
#define WC_KMGU		0x09 // КМГ-У
#define WC_UNGL		0xFC // Резервный пуск
#define WC_NURS		0xFD // Ракетный снаряд
#define WC_GUN		0xFE // Пушка
#define WC_SPPU		0x06 // Пушка подвесная
#define WC_SPS		0x0E // Станция помех 

#define WC_TANK_WD 	0x05 // Бак подкрыльевой
#define WC_TANK_VD 	0x0A // Бак подфюзеляжный
#define WC_TANK_VDH	0x0C // Бак подфюзеляжный повышенной емкости

#define WC_AB_FAB500M62		10 // есть
#define WC_AB_FAB500T		11
#define WC_AB_FAB500TC		12
#define WC_AB_FAB250M62		13 // есть
#define WC_AB_FAB250TC		14 // есть
#define WC_AB_OFAB250T		15
#define WC_AB_OFAB250270	16 // есть
#define WC_AB_CAB250T		17
#define WC_AB_OFAB100120	18 // есть
#define WC_AB_ZAB500Sh		19
#define WC_AB_ZAB500B		20
#define WC_AB_ZAB500400		21
#define WC_AB_ZAB500350		22
#define WC_AB_ZAB250200		23
#define WC_AB_FZAB500M		24
#define WC_AB_BETAB500		25
#define WC_AB_BETAB500ShP	26
#define WC_AB_DAB500		27
#define WC_AB_IAB500		28
#define WC_AB_OFAB100HB		29
#define WC_AB_FAB500M54		30
#define WC_AB_FAB250M54		31
#define WC_AB_KMGU_PTM1		36
#define WC_AB_KMGU_PFM1C	37
#define WC_AB_KMGU_POM1C	38
#define WC_AB_KMGU_AO2		39
#define WC_AB_KMGU_PTAB2	40
#define WC_AB_KMGU_ODC35	41
#define WC_AB_KMGU_PTAB1	42
#define WC_AB_ZB500			43
#define WC_AB_ZB500Sh		44
#define WC_AB_HOCAB100T		47
#define WC_AB_DOCAB100T		48
#define WC_AB_FAB500ShN		55
#define WC_AB_FAB500Sh		56
#define WC_AB_OFAB500P		57
#define WC_AB_OFAB250ShN	58
#define WC_AB_OFAB250Sh		59
#define WC_AB_OFAB100120TU	60
#define WC_AB_OFAB250270TU	61
#define WC_AB_FAB500M54TU	62
#define WC_AB_FAB250M54TU	63
#define WC_AB_P50Sh			67
#define WC_AB_PBK500ZAB2	68
#define WC_AB_PBK500ShOAB0	69
#define WC_AB_PBK500AO2		70
#define WC_AB_PBK500255		71
#define WC_AB_PBK500PTAB0	72
#define WC_AB_PBK500PTAB1	73
#define WC_AB_PBK500225		74
#define WC_AB_PBK500375		75
#define WC_AB_PBK250275		76
#define WC_AB_PBK250		77

// Слово входных разовых команд (от СУО)
union CRK_SUO
{
	long l;
	struct
	{
/*
		unsigned int Adr       : 8; //        Адрес
		unsigned int Code      : 6; //        Признак оружия
		unsigned int AvarNesh  : 1; // бит:15 Аврийный несход
		unsigned int Vibor     : 1; // бит:16 Выбор подвески
		unsigned int Vneshn    : 1; // бит:17 Внешние
		unsigned int IcpSUO    : 1; // бит:18 Исправность СУО
		unsigned int IspBSF    : 1; // бит:19 Исправность БСФ
		unsigned int IspSvz    : 1; // бит:20 Исправность связи
		unsigned int PR		   : 1; // бит:21 "Пуск разрешен"
		unsigned int PodgRuchn : 1; // бит:22 Подготовка ручная
		unsigned int KPDv      : 1; // бит:23 КПДв/Пус.исходн.
		unsigned int Prim_Var  : 4; // Вариант применения
		unsigned int Zahvat    : 1; // бит:28 Захват
		unsigned int Nalich    : 1; // бит:29 Наличие
		unsigned int Otkaz     : 1; // бит:30 Отказ точки подвески
		unsigned int Par	   : 2; //        не используется
*/
		unsigned int Adr       : 8; //  Адрес в линии 9А
		unsigned int Code      : 6; //  Код Оружия
		unsigned int AvarNesh  : 1; //  Несход
		unsigned int Vibor     : 1; //  Выбор
		unsigned int Vneshn    : 1; //  Внешний
		unsigned int IcpSUO    : 1; //  Исправность СУО
		unsigned int IspBSF    : 1; //  Исправность БСФ
		unsigned int IspSvz    : 1; //  Исправность Связи
		unsigned int PR		   : 1; //  Пуск Разрешон
		unsigned int PodgRuchn : 1; //  Подготовка Ручная
		unsigned int KPDv      : 1; //
		unsigned int Glavn     : 1; //  Главный
		unsigned int Tand      : 1; //  Тандем (признак МБД)
		unsigned int DR1       : 1; //  Дальность Разрешонная 1
		unsigned int DR2       : 1; //  Дальность Разрешонная 2
		unsigned int Zahvat    : 1; //  Захват ГСН
		unsigned int Nalich    : 1; //  Наличие
		unsigned int Otkaz     : 1; //  Отказ Т.П.
		unsigned int Nal2AB    : 1; //  Наличие АБ на втором замке тандема
		unsigned int Par       : 1;	//  Чётность линии 9А
	}b;
};

/*
		unsigned int Adr     : 8;
		unsigned int Code    : 6;
		unsigned int NSx     : 1;
		unsigned int Vib     : 1;
		unsigned int Vnesh   : 1;
		unsigned int ISuo    : 1;
		unsigned int IBSF    : 1;
		unsigned int ICv     : 1;
		unsigned int PR      : 1;
		unsigned int PodgR   : 1;
		unsigned int         : 1;
		unsigned int Glavn   : 1;
		unsigned int Tand    : 1;
		unsigned int DR1     : 1;
		unsigned int DR2     : 1;
		unsigned int ZG      : 1;
		unsigned int Nal     : 1;
		unsigned int OtkTP   : 1;
		unsigned int Nal2AB  : 1;
		unsigned int Par     : 1;
*/

#pragma pack( pop )
//---------------------------------------------------------------------------

#endif

