#ifndef NavMathH
#define NavMathH
#define	DOUBLE_NULL	0.0000001
#define	DOUBLE_ZERO(x) (fabs(x) < DOUBLE_NULL)
#define NORM_2PI(aval)      NormAngel(double(aval),0.       , M_PI * 2,true,false)
#define NORM_PI(aval)       NormAngel(double(aval),0.       , M_PI,true,true)
#define NORM_S_PI(aval)     NormAngel(double(aval), -M_PI   , M_PI,true,false)
#define NORM_S_PI_2(aval)   NormAngel(double(aval), -M_PI_2 , M_PI_2,true,true)
#include <math.h>
#include <algorithm>



#ifdef __BORLANDC__
  const double INFINITY = 0.0 / 0.0;
#endif

const	double	gmc2	=	9.80665;
const	double	tan45	=	1;
const	double	tan30	=	0.57735026918962576450914878050196;
//-----------------------------------------------------------------------------
template <class T> T cut(T a,T b,T c) {
    if(b<a)return a; if(b>c)return c; return b;
}
//-----------------------------------------------------------------------------
template <class T> T cut(T a,T b,T c,bool &over) {
    if(b<a){over=true; return a;} if (b>c) {over=true; return c;} over=false; return b;
}
//-----------------------------------------------------------------------------
template <class T> T NormAngel(T aVal,T aEdge1 ,T aEdge2,bool aIncE1, bool aIncE2){
    T lmin  = std::min(aEdge1,aEdge2);
    T lmax  = std::max(aEdge1,aEdge2);
    T ld    = lmax - lmin;
    if(ld == 0.)
        return  aVal;

    if(aIncE1){
        while(aVal <= lmin)
            aVal += ld;
    }else{
        while(aVal < lmin)
            aVal += ld;
    }
    if(aIncE2){
        while(aVal >= lmax)
            aVal -= ld;
    }else{
        while(aVal > lmax)
            aVal -= ld;
    }
    return  aVal;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
///  Устаревшие функции оставлены для совместимости ------------------------
double NavArcTan(double x,double y);
double GlobeDistance(double Lat1,double Lon1,double Lat2,double Lon2);
double GlobeAzimuth  (double Lat1,double Lon1,double Lat2,double Lon2);
void   GlobeTwoGeoPoints(double Lat1,double Lon1,double Lat2,double Lon2,double &L,double &Pel);
void   GlobeAzDist(double Lat0,double Lon0,double H,double A,double D,double &Lat1,double &Lon1);

/**
    Один из способов нахождения точки третьего разворота.
    SGC Result;             //  Ортодромия на Т3
    SGeoPoint   fExecPoint; //  Исполняемая точка
    SGeoPoint   fCC;        //  Точка центра окружности
    double ld = 10000;      //  Дальность упреждения м.
    double la = M_PI / 4;   //  Курс захода рад.
    double lRT = 2000.;     //  Радиус разворота м.
    //---
    double slz;             // Используется для нахождения знака координаты Z
    double  ls;             // дальность до Т3


    SGC     lort = InitGC(fExecPoint,SSinCos(la));  //  Нахождение ортодромии на завершаещем этапе от Т4 до исполняемой точки
    GetSZByPoint(lort,fExecPoint,fCurrentPoint,NULL,&slz);  // Находим положение относительно исполняемой точки
    if(slz < 0)         //  Если слева от ортодромии
        lRT = -lRT;     //      меняем знак радиуса разворота

    GetPointBySZ(lort,fExecPoint,-ld,lRT,&fCC); //  Находим центр окрежности
    bool inRound = !GetGCByZPoints(fCurrentPoint,fCC,-lRT,&Result,&fT3, &ls);   // Получаем координаты и ортодромию на Т3
*/
/*!
 * \brief  SSinCos структура описания угла и основных его тригонометрических функций
 */
struct	SSinCos{
    double	A;      //!< Значние угла в радианах
    double	sinA;   //!< Значение синуса угла
    double	cosA;   //!< Значение косинуса угла
    double	tanA;   //!< Значение тангенса угла
    /*!
     * \brief SSinCos   Инициализация структуры с заданным значением углом 0 градусов
     */
	SSinCos();
    /*!
     * \brief SSinCos   Инициализация структуры с заданным значением
     * \param[in] a Угол в радианах
     */
	SSinCos(double	a);
    /*!
     * \brief Set   Установка занчения угла в радианах
     * \param[in] val
     */
    void    Set(double a);
};
/*!
 * \brief SGeoPoint структура описания географической точки его широты и долготы
 */
struct  SGeoPoint{
    SSinCos Lat;    //!< Широта точки в радианах положительное значение - сверная широта
    SSinCos Lon;    //!< Долгота точки в радианах положительное значение - восточная долгота
    bool    Valid;  //!< Признак достоверности точки
    /*!
     * \brief SGeoPoint Инициализация в точке пересечения экватора и Гринвичевского меридиана (N 00; E 00)
     */
    SGeoPoint(){
        Lat = SSinCos(0);
        Lon = SSinCos(0);
        Valid = true;
    }
    /*!
     * \brief SGeoPoint Инициализация с заданными занчениями координат
     * \param[in] lat   Широта точки в радианах
     * \param[in] lon   Долгота точки в радианах
     */
    SGeoPoint(double lat, double lon){
        Lat = SSinCos(NORM_S_PI_2(lat));
        Lon = SSinCos(NORM_S_PI  (lon));
        Valid   =   true;
    }
    /*!
     * \brief Set   Установка широты и долготы
     * \param lat   Широта точки в радианах
     * \param lon   Долгота точки в радианах
     */
    void    Set(double lat, double lon){
        Lat.Set(lat);
        Lon.Set(lon);
        Valid   =   true;
    }
    /*!
     * \brief SetLat    Установка широты
     * \param[in] lat   Широта точки в радианах
     */
    void    SetLat(double lat){
        Lat.Set(lat);
    }
    /*!
     * \brief SetLon    Установка долготы
     * \param[int] lon  Долгота в радианах
     */
    void    SetLon(double lon){
        Lon.Set(lon);
    }
};
/*!
 * \brief SGC структура описания ортодромии (great circle) по двум точкам.
 *
 *      Ортодромия задается двумя точками. Точкой ее пересечения с экватором и
 *  вертексом (точкой в которой ортодромия пересекает меридиан под прямым углом).
 *  В данном случае ортодромия имеет направление определяемое по знаку параметра A0.
 *  При положительных значениях ось ортодромической долготы ( угловое значение S)
 *  направлена с запада на восток, при отрицательных с востока на запад.
 *
 */
struct	SGC {
    SSinCos	A0;		//!< Угол между меридианом и ортодромией на экваторе
    SSinCos	L0;		//!< Долгота пересечения ортодромии и экватора
    SSinCos	Fv;		//!< Широта вертекса ортодромии
    SSinCos	Lv;		//!< Долгота вертекса ортодромии
	SGC(){
		A0 = 0;
		L0 = 0;
		Fv = 0;
		Lv = 0;
        Valid = false;
	}
    bool    Valid;  //!< Признак проинициализированной ортодромии
};
/*!
     * \brief GetPointsDistance Дальность между точками по ортодромии
     * \param[in] point1    Начальная точка
     * \param[in] point2    Конечная точка
     * \return Дальность от point1 до point2 по ортодромии в метрах
     */
    double  GetPointsDistance(const SGeoPoint &point1,const SGeoPoint &point2);
/*!
     * \brief GetPointsAzimuth Курс ортодромии в точке point1 исходящей
     *          из точки point1 в точку point2
     * \param[in] point1    Начальная точка (для которой будет расчитан азимут)
     * \param[in] point2    Конечная точка
     * \return Курс в радианах
     */
    double  GetPointsAzimuth(const SGeoPoint &point1,const SGeoPoint &point2);
/*!
     * \brief GetPointByAzDist  Получить точку по азимуту и дальности относительно опорной точуки
     * \param[in] point1    Опорная точка относительно которой откладываются азимут и дальность
     * \param[in] dist      Дальность до точки в метрах
     * \param[in] az        Азимут относительно севера на точку в радианах
     * \param[out] point2   Искомая точка.
     * \return
     */
    bool  GetPointByAzDist(const SGeoPoint &point1,double dist,double az,SGeoPoint &point2);
/*!
     * \brief EqualGeoPoint Проверка на совпадение двух географических точек
     * \param[in] point1    Первая точка
     * \param[in] point2    Вторая точка
     * \return  При пространственном совпадении точке выдает true
     */
    bool    EqualGeoPoint(const SGeoPoint &point1,const SGeoPoint &point2);

    /*!
     * \brief InitGC Инициализировать ортодромию по двум точкам
     * \param[in] lat1 Широта первой точки
     * \param[in] lon1 Долгота первой точки
     * \param[in] lat2 Широта второй точки
     * \param[in] lon2 Долгота второй точки
     * \return
     */
    SGC     InitGC(const SSinCos& lat1, const SSinCos& lon1,const SSinCos& lat2,const SSinCos& lon2);
    /*!
     * \brief InitGC
     * \param[in] lat1  Широта первой точки
     * \param[in] lon1  Долгота первой точки
     * \param[in] lat2  Широта второй точки
     * \param[in] lon2  Долгота второй точки
     * \return
     */
    SGC     InitGC(double lat1, double lon1,double lat2,double lon2);
    /*!
     * \brief InitGC Инициализировать ортодромию по двум точкам
     * \param[in] point1    Первая точка
     * \param[in] point2    Вторая точка
     * \return
     */
    SGC     InitGC(const SGeoPoint& point1, const SGeoPoint& point2);
    /*!
     * \brief InitGC Инициализировать ортодромию по точке и углу
     * \param[in] lat1  Широта точки
     * \param[in] lon1  Долгота точки
     * \param[in] a Угол наклона ортодромии в точке в радианах (от 0 - \pi - направление ортодромии с запада на восток \pi - 2\pi - c запада на восток)
     * \return
     */
    SGC     InitGC(double lat1, double lon1,double a);
    /*!
     * \brief InitGC Инициализировать ортодромию по точке и углу
     * \param[in] lat1  Широта точки
     * \param[in] lon1  Долгота точки
     * \param[in] a Угол наклона ортодромии в точке в радианах (от 0 - \pi - направление ортодромии с запада на восток \pi - 2\pi - c запада на восток)
     * \return
     */
    SGC     InitGC(const SSinCos& lat1, const SSinCos& lon1, const SSinCos &a);
    /*!
     * \brief InitGC Инициализировать ортодромию по точке и углу
     * \param[in] point Координаты точки
     * \param[in] a Угол наклона ортодромии в точке в радианах (от 0 - \pi - направление ортодромии с запада на восток \pi - 2\pi - c запада на восток)
     * \return
     */
    SGC     InitGC(const SGeoPoint& point, const SSinCos &a);
    /*!
     * \brief GetOrtCrossPoint Получение точек пересечения двух ортодромий
     * \param[in] agc   Первая ортодромия
     * \param[in] agc1  Вторая ортодромия
     * \param[out] lpoint1 Первая точка пересечения
     * \param[out] lpoint2 Вторая точка пересечения
     */
    void    GetOrtCrossPoint(const SGC& agc,const SGC& agc1,SGeoPoint *lpoint1, SGeoPoint *lpoint2);
    /*!
     * \brief GetOrtCrossAngle Угол между первой и второй ортодромией
     * \param[in] agc   Первая ортодромия
     * \param[in] agc1  Вторая ортодроми\
     * \return   Угол между первой и второй ортодромией в радианах
     */
    double  GetOrtCrossAngle(const SGC& agc,const SGC& agc1);

    /*!
     * \brief GetPointGCByS Получение точки ортодромии по координате S
     * \param[in] agc   Заданная ортодромия
     * \param[in] lO    Точка ортодромии центр ортодромических координат
     * \param[in] s     Координата S в метрах
     * \param Point Географическая точка (широта и долгота в радианах)
     */
    void    GetPointGCByS(const SGC& agc, const SGeoPoint &lO, double s, SGeoPoint *Point);
    /*!
     * \brief GetAzGC   Получние угла наклона (курса) ортодромии в заданной точке
     * \param[in] agc   Заданная ортодроия
     * \param[in] lat   Широта заданной точки
     * \param[in] lon   Долгота заданной точки
     * \return  Угол наклона (курс) ортодромии в радианах
     */
    double	GetAzGC(const SGC& agc, const SSinCos &lat, const SSinCos& lon);
    /*!
     * \brief GetAzGC   Получние угла наклона (курса) ортодромии в заданной точке
     * \param[in] agc   Заданная ортодроия
     * \param[in] lat   Широта заданной точки
     * \param[in] lon   Долгота заданной точки
     * \return  Угол наклона (курс) ортодромии в радианах
     */
    double	GetAzGC(const SGC& agc, double lat, double lon);
    /*!
     * \brief GetAzGC   Получние угла наклона (курса) ортодромии в заданной точке
     * \param[in] agc   Заданная ортодроия
     * \param[in] Point Заданная точка
     * \return  Угол наклона (курс) ортодромии в радианах
     */
    double	GetAzGC(const SGC& agc, const SGeoPoint &Point);
    /*!
     * \brief GetGCByZPoints    Получение ортодромии по точке с известный координатой Z. Предполагается что S больше 0.
     *     Данная функция может использоваться для нахождения точки третье разворота, по известному центру окружности и радиусу разворота.
     *  В этом случае Point0 - текущие координаты, PointZ - координаты центра окружности, z - радиус разворота. Знак радиуса разворота
     *  совпадает со знакаом координаты Z текущего местоположения относительно исполняемой ортодромии
     * Point1 - координаты точки третьего разворота, agc - ортодромия на Т3, as - дальность до Т3.
     * Возвращаемое значение false говорит о нахождение внутри круга. В этом случае Point1 содержит координаты точки находящейся на пресечении окружности
     * и радиуса проходящего через точку Point0
     *
     * \param[in] Point0    Точка начала отсчета ортодромических координат
     * \param[in] PointZ    Точка с известной координатой Z
     * \param[in] z         Координата Z заданой точки
     * \param[out] agc      Расчитанная ортодромия
     * \param[out] Point1   Точка на ортодромии проекция точки PointZ на ортодромию
     * \param[out] as       Координата S заданной точки (всегда больше либо равно 0)
     * \return  true если расчет ортодромии возможен
     */
    bool    GetGCByZPoints(const SGeoPoint &Point0, const SGeoPoint &PointZ, double z, SGC* agc, SGeoPoint* Point1, double *as = NULL);
    /*!
     * \brief GetPointBySZ  Получение географических координат по известным ортодромическим S и Z.
     * \param[in] agc   Заданная ортодромия
     * \param[in] Point0    Центр ортодромических координат
     * \param[in] s         Координата S
     * \param[in] z         Координата Z
     * \param[out] Point1   Искомые географические координаты
     */
    void    GetPointBySZ(const SGC& agc, const SGeoPoint &Point0, double s, double z, SGeoPoint *Point1);
    /*!
     * \brief GetSZByPoint  Получение ортодромических координат SZ по географическим
     * \param[in] agc   Заданная ортодромия
     * \param[in] latP0 Широта точки центра ортодромических координат
     * \param[in] lonP0 Долгота точки центра ортодромических координат
     * \param[in] lat   Широта заданной точки
     * \param[in] lon   Долгота заданной точки
     * \param[out] s     Ортодромическая кооридната S заданной точки
     * \param[out] z     Ортодромическая координата Z заданной точки
     */
    void	GetSZByPoint(const SGC& agc, double  latP0, double  lonP0, double  lat, double  lon, double *s, double *z);
    /*!
     * \brief GetSZByPoint  Получение ортодромических координат SZ по географическим
     * \param[in] agc   Заданная ортодромия
     * \param[in] latP0 Широта точки центра ортодромических координат
     * \param[in] lonP0 Долгота точки центра ортодромических координат
     * \param[in] lat   Широта заданной точки
     * \param[in] lon   Долгота заданной точки
     * \param[out] s     Ортодромическая кооридната S заданной точки
     * \param[out] z     Ортодромическая координата Z заданной точки
     */
    void	GetSZByPoint(const SGC& agc, const SSinCos &latP, const SSinCos &lonP, const SSinCos& lat, const SSinCos& lon, double *s, double *z);
    /*!
     * \brief GetSZByPoint  Получение ортодромических координат SZ по географическим
     * \param[in] agc       Заданная ортодромия
     * \param[in] PointP    Точка центра ортодромических координат
     * \param[in] Point     Заданная точка
     * \param[out] s     Ортодромическая кооридната S заданной точки
     * \param[out] z     Ортодромическая координата Z заданной точки
     */
    void	GetSZByPoint(const SGC& agc, const SGeoPoint &PointP, const SGeoPoint &Point, double *s, double *z);				//

// ------------------ Получение т3 разворота по исполняемой точке, т4, текущей точке и радиусу разворота.
/*    bool    GetT3By3Point(const SGeoPoint &Point0,const SGeoPoint &Point4,const SGeoPoint &PointC, double R,SGeoPoint *Point3, SGeoPoint *PointCenter = NULL);
    bool    GetT3By2PointAzD(const SGeoPoint &Point0,double az, double d, const SGeoPoint &PointC, double R, SGeoPoint *Point3, SGeoPoint *PointCenter = NULL);
*/

#endif
