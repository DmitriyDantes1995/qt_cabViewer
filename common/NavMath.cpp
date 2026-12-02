
#include "NavMath.h"
//#include "Common_Func.h"
#include "ConvertUnit.h"
#ifndef	NULL
	#define	NULL	0
#endif
const int GlobeRadius = 6373000;

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
double NavArcTan(double x,double y) {
  double Res=0,t;
  if (fabs(y)<0.0000000001) {
     if (fabs(x)<0.0000000001) Res=0; else
     if (x<0) Res=3*M_PI/2; else Res=M_PI/2;
  } else {
     t=atan(fabs(x/y));
     if (x>=0 && y>0) Res=t     ; else
     if (x>=0 && y<0) Res=M_PI-t; else
     if (x< 0 && y<0) Res=M_PI+t; else
     if (x< 0 && y>0) Res=2*M_PI-t;
  }
  return Res;
}
//-----------------------------------------------------------------------------
void GlobeTwoGeoPoints(double Lat1,double Lon1,double Lat2,double Lon2,double &L,double &Pel) {
  double x,y,z,b1,b2,b3,sinx,siny,sinz,cosx,cosy,cosz,ro;
  x=Lat1; y=Lat2; z=Lon2-Lon1;
  sinx=sin(x); siny=sin(y); sinz=sin(z);
  cosx=cos(x); cosy=cos(y); cosz=cos(z);
  b1=cosy*sinz;
  b2=cosx*siny-sinx*cosy*cosz;
  b3=sinx*siny+cosx*cosy*cosz;
  Pel=NavArcTan(b1,b2);
  ro=b1*sin(Pel)+b2*cos(Pel);
  L =NavArcTan(ro,b3)*6379710;
}
//-----------------------------------------------------------------------------
double GlobeDistance(double Lat1,double Lon1,double Lat2,double Lon2) {
  double d=sin(Lat1)*sin(Lat2)+cos(Lat1)*cos(Lat2)*cos(Lon2-Lon1);
  return acos(cut(-1.,d,1.))*GlobeRadius;
}
//-----------------------------------------------------------------------------
double GlobeAzimuth(double Lat1,double Lon1,double Lat2,double Lon2) {
  double Res,t,f1,l1,f2,l2;
  f1=Lat1; l1=Lon1; f2=Lat2; l2=Lon2;
  if (l2==l1) {if (f2>f1) Res=0; else Res=M_PI;} else {
    if (sin(l2-l1)==0) { if (f1+f2>=0) Res=0; else Res=M_PI; } else
    if (fabs(cos(f2))<0.000001) {
      if (f2>0) Res=0; else Res=M_PI;
    } else {
      t=(cos(f1)*sin(f2)/cos(f2)-sin(f1)*cos(l2-l1))/sin(l2-l1);
      if (t) {
        t=atan(1/t); Res=t;
        if (((l2-l1>0) && (l2-l1<M_PI) && (t<0)) ||
            ((l2-l1<0) && (l1-l2<M_PI) && (t>0)) ||
            ((l2-l1>0) && (l2-l1>M_PI) && (t>0)) ||
            ((l2-l1<0) && (l1-l2>M_PI) && (t<0))) Res=t+M_PI;
      } else {
        if ((l2-l1<=M_PI) && (l2-l1>0)) Res=M_PI/2;
        else Res=-M_PI/2;
      }
    }
  }
  while (Res<     0) Res=Res+2*M_PI;
  while (Res>2*M_PI) Res=Res-2*M_PI;
  return Res;
}
//-----------------------------------------------------------------------------
void GlobeAzDist(double Lat0,double Lon0,double H,double A,double D,double &Lat1,double &Lon1) {
  double R,L,P,Q,S,dl,df,cosA,sinL,cosL,sinLat0,cosLat0;                       //Все входные параметры в СИ (радианы и метры)
  const double LimitD = 0.000000001,LimitA = 0.1;
  cosA=cos(A); sinLat0=sin(Lat0); cosLat0=cos(Lat0);
  R=6378245.0*(1.0-0.0033523299*sinLat0*sinLat0); dl=D*D-H*H;

  if (dl>1) L=sqrt(dl)/R; else L=0.;


  sinL=sin(L); cosL=cos(L); P=sinL*sin(A); Q=cosL*cosLat0-sinL*sinLat0*cosA;
  S=cosL*sinLat0+sinL*cosLat0*cosA;
  if (fabs(P)>LimitD && fabs(Q)>LimitD) dl=atan2(P,Q); else dl=0;
  if (fabs(dl   )<LimitA) Lon1=Lon0+dl       ; else
  if (fabs(dl-M_PI)<LimitA) Lon1=Lon0+dl-M_PI; else
  if (fabs(dl+M_PI)<LimitA) Lon1=Lon0+dl+M_PI;
  L=sqrt(P*P+Q*Q);
  if (fabs(S)>LimitD && fabs(L)>LimitD) Lat1=atan2(S,L); else Lat1=Lat0;
  df=Lat1-Lat0;
  if (fabs(df     )<LimitA) Lat1=Lat0+df     ; else
  if (fabs(df-M_PI)<LimitA) Lat1=Lat0+df-M_PI; else
  if (fabs(df+M_PI)<LimitA) Lat1=Lat0+df+M_PI;
}
//-----------------------------------------------------------------------------
SSinCos::SSinCos(){
	A = 0;
    sinA = 0;
    cosA = 1.;
    tanA = 0.;
}
//-----------------------------------------------------------------------------
SSinCos::SSinCos(double	a){
	A = a;
	sinA = sin(a);
	cosA = cos(a);
    if(DOUBLE_ZERO(cosA))
		tanA = INFINITY;
	tanA = sinA / cosA;
}
//-----------------------------------------------------------------------------
void    SSinCos::Set(double a){
    A = a;
    sinA = sin(a);
    cosA = cos(a);
    if(DOUBLE_ZERO(cosA))
        tanA = INFINITY;
    tanA = sinA / cosA;
}
//-----------------------------------------------------------------------------
double  GetPointsDistance(const SGeoPoint &point1,const SGeoPoint &point2){                             //  Дальность между точками по ортодромии
    double d = point1.Lat.sinA * point2.Lat.sinA + point1.Lat.cosA * point2.Lat.cosA * cos( point2.Lon.A - point1.Lon.A );
    return acos(cut(-1.,d,1.)) * GlobeRadius;
}
//-----------------------------------------------------------------------------
double  GetPointsAzimuth(const SGeoPoint &point1,const SGeoPoint &point2){                              //  Истинный курс в точке Point1 на точку  Point2
    SGC lort = InitGC(point1,point2);
    return  GetAzGC(lort,point1);
}
//-----------------------------------------------------------------------------
bool  GetPointByAzDist(const SGeoPoint &point1,double dist,double az,SGeoPoint &point2){
    if(!point1.Valid)
        return  false;
    if(DOUBLE_ZERO(dist)){
        point2 = point1;
    } else {
        GetPointGCByS(InitGC(point1,NORM_2PI(az)),point1,dist, &point2);
    }
    return true;
}
//-----------------------------------------------------------------------------
bool    EqualGeoPoint(const SGeoPoint &point1,const SGeoPoint &point2){
    return  DOUBLE_ZERO(point1.Lat.A - point2.Lat.A) && DOUBLE_ZERO(point1.Lon.A - point2.Lon.A);
}
//-----------------------------------------------------------------------------
SGC InitGC(const SSinCos& lat1, const SSinCos& lon1,const SSinCos& lat2,const SSinCos& lon2){	// Инициализировать ортодромию по двум точкам
	SGC	Result;
    Result.Valid = true;
	if(DOUBLE_ZERO(lon1.A - lon2.A)){	// долготы равны, ортодромия совпадает с меридианом
        if(NORM_2PI(lat2.A - lat1.A) < M_PI)
            Result.A0 = SSinCos(0);
        else
            Result.A0 = SSinCos(-M_PI);
        Result.L0 = SSinCos(NORM_S_PI   (lon1.A));
        Result.Fv = SSinCos(M_PI_2);
        Result.Lv = SSinCos(NORM_S_PI   (lon1.A + M_PI_2));
//        trace_debug("A0 = %f,L0 = %f, Fv = %f, Lv = %f",Result.A0.A * rad2deg,Result.L0.A * rad2deg,Result.Fv.A * rad2deg,Result.Lv.A * rad2deg);
        return	Result;
	}
	if( DOUBLE_ZERO(lat1.cosA)){		// Начальная точка на полюсе
        Result.A0 = SSinCos(0);
        Result.L0 = SSinCos(NORM_S_PI   (lon2.A - M_PI));
        Result.Fv = SSinCos(M_PI_2);
        Result.Lv = SSinCos(NORM_S_PI   (lon2.A - M_PI_2));
//        trace_debug("A0 = %f,L0 = %f, Fv = %f, Lv = %f",Result.A0.A * rad2deg,Result.L0.A * rad2deg,Result.Fv.A * rad2deg,Result.Lv.A * rad2deg);
        return	Result;
	}
	if( DOUBLE_ZERO(lat2.cosA)){		// Конечная точка на полюсе
        Result.A0 = SSinCos(0);
        Result.L0 = SSinCos(NORM_S_PI   (lon1.A + M_PI));
        Result.Fv = SSinCos(M_PI_2);
        Result.Lv = SSinCos(NORM_S_PI   (lon1.A + M_PI_2));
//        trace_debug("A0 = %f,L0 = %f, Fv = %f, Lv = %f",Result.A0.A * rad2deg,Result.L0.A * rad2deg,Result.Fv.A * rad2deg,Result.Lv.A * rad2deg);
        return	Result;
	}
	if( DOUBLE_ZERO(lat1.sinA)){		// Начальная точка лежит на экваторе
        Result.Lv = SSinCos(NORM_S_PI   (lon1.A + M_PI_2));
        Result.L0 = SSinCos(NORM_S_PI   (Result.Lv.A - M_PI_2));
		if( DOUBLE_ZERO(lat2.sinA)){		// Конечная точка лежит на экваторе - ортодромия экватор
            if(NORM_2PI(lon2.A - lon1.A) < M_PI)
                Result.A0 = SSinCos(M_PI_2);
            else
                Result.A0 = SSinCos(-M_PI_2);
            Result.Fv = SSinCos(NORM_S_PI_2 (M_PI_2 - Result.A0.A));
		}else{
//            Result.A0 = SSinCos(atan(2 /  (lat2.tanA * (tan((lon2.A - Result.L0.A)/2) + 1 / tan((lon2.A - Result.L0.A)/2)))));
            if(NORM_2PI(lon2.A - lon1.A) < M_PI)
                Result.A0 = SSinCos(NORM_PI        (atan(2 /  (lat2.tanA * (tan((lon2.A - Result.L0.A)/2) + 1 / tan((lon2.A - Result.L0.A)/2)))))       );
            else
                Result.A0 = SSinCos(NORM_PI         (atan(2 /  (lat2.tanA * (tan((lon2.A - Result.L0.A)/2) + 1 / tan((lon2.A - Result.L0.A)/2))))) - M_PI);
            Result.Fv = SSinCos(NORM_S_PI_2 (M_PI_2 - Result.A0.A));
		}
    } 	if( DOUBLE_ZERO(lat2.sinA)){		// Конечеая точка лежит на экваторе
        Result.Lv = SSinCos(NORM_S_PI   (lon2.A + M_PI_2));
        Result.L0 = SSinCos(NORM_S_PI   (Result.Lv.A - M_PI_2));
        if(NORM_2PI(lon2.A - lon1.A) > M_PI)
            Result.A0 = SSinCos(NORM_PI        (atan(2 /  (lat1.tanA * (tan((lon1.A - Result.L0.A)/2) + 1 / tan((lon1.A - Result.L0.A)/2)))))       );
        else
            Result.A0 = SSinCos(NORM_PI         (atan(2 /  (lat1.tanA * (tan((lon1.A - Result.L0.A)/2) + 1 / tan((lon1.A - Result.L0.A)/2))))) - M_PI);
        Result.Fv = SSinCos(NORM_S_PI_2 (M_PI_2 - Result.A0.A));

    } else{
    	if(DOUBLE_ZERO(lat2.A-lat1.A)){
    		Result.L0 = SSinCos(NORM_S_PI   ((lon2.A+lon1.A)/2-M_PI_2));
    	} else {
    		Result.L0 = SSinCos(NORM_S_PI   ((lon2.A+lon1.A)/2-atan(tan((lon2.A-lon1.A)/2)*sin(lat1.A+lat2.A)/sin(lat2.A-lat1.A))));
    	}
        Result.Lv = SSinCos(NORM_S_PI   (Result.L0.A + M_PI_2));
        if(DOUBLE_ZERO(lon2.A - Result.L0.A)){
            Result.A0 = lon2.A;
        } else {
            if(NORM_2PI(lon2.A - lon1.A) < M_PI)
                Result.A0 = SSinCos(NORM_PI        (atan(2 /  (lat2.tanA * (tan((lon2.A - Result.L0.A)/2) + 1 / tan((lon2.A - Result.L0.A)/2)))))       );
            else
                Result.A0 = SSinCos(NORM_PI         (atan(2 /  (lat2.tanA * (tan((lon2.A - Result.L0.A)/2) + 1 / tan((lon2.A - Result.L0.A)/2))))) - M_PI);
        }

        Result.Fv = SSinCos(NORM_S_PI_2 (M_PI_2 - Result.A0.A));
	}
//    trace_debug("A0 = %f,L0 = %f, Fv = %f, Lv = %f",Result.A0.A * rad2deg,Result.L0.A * rad2deg,Result.Fv.A * rad2deg,Result.Lv.A * rad2deg);


    return	Result;
}
//-----------------------------------------------------------------------------
SGC InitGC(const SGeoPoint& point1, const SGeoPoint& point2){
    return	InitGC(point1.Lat,point1.Lon,point2.Lat,point2.Lon);
}
//-----------------------------------------------------------------------------
SGC InitGC(double lat1, double lon1,double lat2,double lon2){									//
	return	InitGC(SSinCos(lat1),SSinCos(lon1),SSinCos(lat2),SSinCos(lon2));
}
//-----------------------------------------------------------------------------
SGC InitGC(const SSinCos& lat1, const SSinCos& lon1,const SSinCos &a){									// Инициализировать ортодромию по точке и углу
	SGC	Result;
    Result.Valid = true;
    SSinCos l_a = SSinCos(NORM_S_PI     (a.A));
	if( DOUBLE_ZERO(lat1.cosA)){		// Начальная точка на полюсе
        Result.A0 = SSinCos(0);
        Result.Fv = SSinCos(M_PI_2);
        Result.Lv = SSinCos(NORM_S_PI   (l_a.A + M_PI_2));
        Result.L0 = SSinCos(NORM_S_PI   (Result.Lv.A - M_PI_2));
		return	Result;
	}
    if(DOUBLE_ZERO(l_a.sinA)){            // долготы равны, ортодромия совпадает с меридианом
        if(l_a.cosA > 0 )
            Result.A0 = SSinCos(0);
        else
            Result.A0 = SSinCos(-M_PI);
        Result.L0 = SSinCos(NORM_S_PI   (lon1.A));
        Result.Fv = SSinCos(M_PI_2);
        Result.Lv = SSinCos(NORM_S_PI   (lon1.A + M_PI_2));
//        trace_debug("A0 = %f,L0 = %f, Fv = %f, Lv = %f, a = %f",Result.A0.A * rad2deg,Result.L0.A * rad2deg,Result.Fv.A * rad2deg,Result.Lv.A * rad2deg,l_a.A * rad2deg);
        return	Result;
    }
	if( DOUBLE_ZERO(lat1.sinA)){		// Начальная точка лежит на экваторе
        Result.Lv = SSinCos(NORM_S_PI   (lon1.A + M_PI_2));
        Result.L0 = SSinCos(NORM_S_PI   (Result.Lv.A - M_PI_2));
        Result.A0 = SSinCos(l_a.A);
        if(l_a.A > 0)
            Result.Fv = SSinCos(M_PI_2 - Result.A0.A);
        else
            Result.Fv = SSinCos(-M_PI_2 - Result.A0.A);
    }else{
        if(DOUBLE_ZERO(l_a.cosA)){	// Курс 90 - точка вертекса
            Result.Lv = SSinCos(NORM_S_PI   (lon1.A));
            Result.L0 = SSinCos(NORM_S_PI   (lon1.A - M_PI_2));
            Result.Fv = SSinCos(NORM_S_PI_2 (lat1.A));
            if(l_a.A > 0)
                Result.A0 = SSinCos(NORM_PI   (M_PI_2 - Result.Fv.A));
            else
                Result.A0 = SSinCos(NORM_PI   (M_PI_2 - Result.Fv.A) - M_PI);
        } else {
            if(l_a.A > M_PI_2 || (l_a.A < - M_PI_2 ))
                Result.Fv = SSinCos(NORM_S_PI_2 (-acos(cut(-1., lat1.cosA*l_a.sinA, 1.))));
            else
                Result.Fv = SSinCos(NORM_S_PI_2 (acos(cut(-1., lat1.cosA*l_a.sinA, 1.))));
            if(l_a.A > 0)
                Result.A0 = SSinCos(NORM_PI   (M_PI_2 - Result.Fv.A));
            else
                Result.A0 = SSinCos(NORM_PI   (M_PI_2 - Result.Fv.A) - M_PI);

            Result.Lv = SSinCos(NORM_S_PI   (acos(cut(-1., lat1.tanA/Result.Fv.tanA, 1.) ) + lon1.A));
            Result.L0 = SSinCos(NORM_S_PI   (Result.Lv.A - M_PI_2));

		}
	}
//    trace_debug("A0 = %f,L0 = %f, Fv = %f, Lv = %f, a = %f",Result.A0.A * rad2deg,Result.L0.A * rad2deg,Result.Fv.A * rad2deg,Result.Lv.A * rad2deg,l_a.A * rad2deg);
    return	Result;
}
//-----------------------------------------------------------------------------
SGC InitGC(const SGeoPoint& point, const SSinCos &a){
	SGC	Result;
	Result.Valid = point.Valid;
	if(Result.Valid)
		Result = InitGC(point.Lat,point.Lon,a);
    return	Result;
}
//-----------------------------------------------------------------------------
SGC InitGC(double lat1, double lon1,double a){													//
    return	InitGC(SSinCos(lat1),SSinCos(lon1),SSinCos(a));
}
//-----------------------------------------------------------------------------
void    GetOrtCrossPoint(const SGC& agc,const SGC& agc1,SGeoPoint *lpoint1, SGeoPoint *lpoint2){
    double  llon, llat;
    if(DOUBLE_ZERO(agc.Fv.cosA) && !DOUBLE_ZERO(agc1.Fv.cosA)){
        llon = agc.L0.A;
        llat = atan(agc1.Fv.tanA * cos(agc1.Lv.A - llon));
    } else {
    if(DOUBLE_ZERO(agc1.Fv.cosA) && !DOUBLE_ZERO(agc.Fv.cosA)){
        llon = agc1.L0.A;
        llat = atan(agc.Fv.tanA * cos(agc.Lv.A - llon));
    } else {
    if(DOUBLE_ZERO(agc.Fv.cosA) && DOUBLE_ZERO(agc1.Fv.cosA)){
        llat = M_PI_2;
        llon = agc.L0.A;
    } else{
        double a = agc1.Fv.tanA* agc1.Lv.cosA - agc.Fv.tanA * agc.Lv.cosA ;
        double b = agc.Fv.tanA * agc.Lv.sinA  - agc1.Fv.tanA* agc1.Lv.sinA;
        llon = atan( a / b );
        llat = atan(agc.Fv.tanA * cos(agc.Lv.A - llon));
        if(DOUBLE_ZERO (b)){
            llon = M_PI_2;
            llat = atan(agc.Fv.tanA * cos(agc.Lv.A - llon));
        }
    }}}

    if(lpoint1 != NULL){
        lpoint1->Lat = SSinCos(llat);
        lpoint1->Lon = SSinCos(llon);
    }
    if(lpoint2 != NULL){
        lpoint2->Lat = SSinCos(NORM_S_PI_2 (- llat));
        lpoint2->Lon = SSinCos(NORM_S_PI(llon + M_PI));
    }
}
//-----------------------------------------------------------------------------
double  GetOrtCrossAngle(const SGC& agc,const SGC& agc1){
    double  Result = 0.;
    Result =    acos(cut(-1.,agc.A0.cosA * agc1.A0.cosA * cos(agc.L0.A - agc1.L0.A) +  agc.A0.sinA * agc1.A0.sinA,1.));
//    trace_debug("A0 = %f,L0 = %f,A0 = %f,L0 = %f, Gamms = %f",agc.A0.A * rad2deg,agc.L0.A * rad2deg,agc1.A0.A * rad2deg,agc1.L0.A * rad2deg,Result * rad2deg);
    return  Result;
}
//-----------------------------------------------------------------------------
void    GetPointGCByS(const SGC& agc, const SGeoPoint &lO, double s, SGeoPoint *Point){                             // Получение точки на ортодромии по дальности
    SSinCos ls = s / GlobeRadius;
    if(Point == NULL)
        return  ;
    if(!agc.Valid || !lO.Valid){
    	Point->Valid = false;
    	return	;
    }
    SSinCos lb = SSinCos(GetAzGC(agc, lO.Lat, lO.Lon) );
    double lt = ls.cosA * lO.Lat.sinA + ls.sinA * lO.Lat.cosA * lb.cosA;
    lt = cut(-1., lt , 1.);
    Point->Lat = SSinCos(asin(lt) );
    if( DOUBLE_ZERO(agc.Fv.cosA) || DOUBLE_ZERO(Point->Lat.cosA)){   // Если вертекс на полюсе
        Point->Lon = lO.Lon;
    } else {
        double lt = (lb.sinA * ls.sinA) / Point->Lat.cosA;
        lt = cut(-1., lt , 1.);
        Point->Lon = SSinCos(lO.Lon.A + asin(lt));
    }
    Point->Valid = true;
}
//-----------------------------------------------------------------------------
double	GetAzGC(const SGC& agc, const SSinCos& /*lat*/, const SSinCos& lon){									// Угол ортодромии и заданной точке
    double  Result = 0.;
    if(agc.A0.A >= 0)
        Result = NORM_2PI(acos(cut(-1.,sin(agc.Lv.A - lon.A) * agc.Fv.sinA ,1.)));
    else
        Result = NORM_2PI(acos(cut(-1.,sin(agc.Lv.A - lon.A) * agc.Fv.sinA, 1.)) + M_PI);
    return	Result;
}
//-----------------------------------------------------------------------------
double	GetAzGC(const SGC& agc, double lat, double lon){													//
    return	GetAzGC(agc,SSinCos(lat),SSinCos(lon));
}
//-----------------------------------------------------------------------------
double	GetAzGC(const SGC& agc, const SGeoPoint &Point){
    return	GetAzGC(agc,Point.Lat,Point.Lon);
}
//-----------------------------------------------------------------------------
bool    GetGCByZPoints(const SGeoPoint &Point0, const SGeoPoint &PointZ, double z, SGC* agc, SGeoPoint* Point1, double *as){ //  Получене ортодромии и точки по двум точкам и z ( s всегда положительная)
	if(!Point0.Valid || !PointZ.Valid)

    if(EqualGeoPoint(Point0,PointZ)){
    	if(agc != NULL)
    		agc->Valid = false;
    	if(Point1 != NULL)
    		Point1->Valid = false;
        return  false;
    }
    SGC lort = InitGC(Point0,PointZ);
    double ld;
    double ls;
    SSinCos lz = (z / GlobeRadius);

    GetSZByPoint(lort,PointZ,Point0,&ld,NULL);
    ld = ld / GlobeRadius;
    double lb = GetAzGC(lort,Point0);
    bool    inRound = false;    // Признак нахождения внути круга  ( s > z )
    SGC lT3Ort;
        if(DOUBLE_ZERO(sin(ld))){
            if(z > 0)
                lT3Ort    = InitGC(Point0,SSinCos(lb  - M_PI_2));
            else
                lT3Ort    = InitGC(Point0,SSinCos(lb  + M_PI_2));
            ls = 0;
            if (Point1 != NULL){
                *Point1 = Point0;
            }
            if(as != NULL)
                *as = ls * GlobeRadius;
        }else{
            double  lz_ld = cut(-1., lz.sinA / sin(ld), 1.,inRound);
            double  la;
            la = asin(lz_ld);

            if(inRound){  // Если находимся внутри круга надо найти точку касания на продолжении радиуса проходящего через текущее местоположение
                lT3Ort    = InitGC(PointZ,Point0);
                ls = fabs(lz.A);
                if (Point1 != NULL){
                    GetPointBySZ(lT3Ort,PointZ,ls * GlobeRadius, 0 ,Point1);
                    lT3Ort    = InitGC(Point0,SSinCos(lb  - la));
                }
                if(as != NULL)
                    *as = 0;
            } else {
                lT3Ort    = InitGC(Point0,SSinCos(lb  - la));
                if(DOUBLE_ZERO(lz.cosA))
                    ls      = 0;
                else{
                    double lt = cut(-1.,cos(ld)/lz.cosA,1.);
                    ls      = acos(lt);
                }
                if (Point1 != NULL){
                    GetPointBySZ(lT3Ort,Point0,ls * GlobeRadius, 0 ,Point1);
                }
                if(as != NULL)
                    *as = ls * GlobeRadius;
            }

        }

    if(agc != NULL){
    	*agc = lT3Ort;
    }
    return  !inRound;
}
//-----------------------------------------------------------------------------
void    GetPointBySZ(const SGC& agc, const SGeoPoint &Point0, double s, double z, SGeoPoint *Point1){	// Получение точки по S и Z
    SGeoPoint lpointP;
    GetPointGCByS(agc,Point0,s,&lpointP);
    double lb = GetAzGC(agc, lpointP);
    SGC lzort = InitGC(lpointP,SSinCos(lb + M_PI_2));
    GetPointGCByS(lzort,lpointP,z,Point1);
}
//-----------------------------------------------------------------------------
void	GetSZByPoint(const SGC& agc, const SSinCos &latP, const SSinCos& lonP, const SSinCos& lat, const SSinCos& lon, double *s, double *z){	// Получение S и Z до ортодромии
    double  lz = 0.;
    double  ls = 0.;
    double  lcosl = 0.;
    if(agc.A0.A >= 0.){
        double lt = - lat.sinA * agc.Fv.cosA + lat.cosA * agc.Fv.sinA * cos(lon.A - agc.Lv.A);
        lt = cut(-1., lt , 1.);
        lz  =   asin(lt);
    } else {
        double lt =   lat.sinA * agc.Fv.cosA - lat.cosA * agc.Fv.sinA * cos(lon.A - agc.Lv.A);
        lt = cut(-1., lt , 1.);
        lz  =   asin(lt);
    }

    if(DOUBLE_ZERO(lz - M_PI_2)){
        ls  =   0;
    }else{
        lcosl = lat.sinA * latP.sinA   + lat.cosA * latP.cosA * cos(lonP.A - lon.A);
        double lt = cut(-1.,lcosl / cos(lz),1.);
        ls  =   acos(lt);
        SGC lgc = InitGC(lat,lon,latP,lonP);
        double la = GetOrtCrossAngle(agc,lgc);
        if(fabs(NORM_S_PI(la) )<M_PI_2){
            ls = -ls;
        }
    }
    if(z != NULL)
        *z = lz * (GlobeRadius);
    if(s != NULL)
        *s = ls * (GlobeRadius);

/*
Математически трёхгранник в ГСК можно перевести в трёхгранники связной системы координат тремя посл. поворотами.
1. По оси Z на угол \Phi_z=-H — угол курса. Курс по традиции отсчитывается по часовой стрелке \Phi_z — по общим правилам — против часовой.
2. По оси X на угол \Phi_x=\vartheta — угол тангажа.
3. По оси Y на угол \Phi_y=\gamma — угол крена.
В матричной форме переход между географической и связной системой координат осуществляется по формуле

\begin{bmatrix}
  X_b\\
  Y_b\\
  Z_b
\end{bmatrix}

=

\begin{bmatrix}  
  C_{11} & C_{12} & C_{13} \\
  C_{21} & C_{22} & C_{23} \\
  C_{31} & C_{32} & C_{33} \\
\end{bmatrix} 

*
 
\begin{bmatrix}  
  X_g \\
  Y_g\\
  Z_g
\end{bmatrix}    

    C_{11}=\cos\Phi_y*\cos\Phi_z-\sin\Phi_x*\sin\Phi_y*\sin\Phi_z
    C_{12}=\cos\Phi_y*\sin\Phi_z+\sin\Phi_x*\sin\Phi_y*\cos\Phi_z
    C_{13}=-\cos\Phi_x*\sin\Phi_y
    C_{21}=-\cos\Phi_x*\sin\Phi_y
    C_{22}=-\cos\Phi_z*\sin\Phi_x
    C_{23}=\sin\Phi_x
    C_{31}=\sin\Phi_y*\cos\Phi_z+\sin\Phi_x*\cos\Phi_y*\sin\Phi_z
    C_{32}=\sin\Phi_y*\sin\Phi_x-\sin\Phi_x*\cos\Phi_y*\cos\Phi_z
    C_{33}=\cos\Phi_x*\cos\Phi_y*/
}
//-----------------------------------------------------------------------------
void	GetSZByPoint(const SGC& agc, double  latP, double  lonP, double  lat, double  lon, double *s, double *z){				//
    GetSZByPoint(agc,SSinCos(latP),SSinCos(lonP),SSinCos(lat),SSinCos(lon),s,z);
}
//-----------------------------------------------------------------------------
void	GetSZByPoint(const SGC& agc, const SGeoPoint &PointP, const SGeoPoint &Point, double *s, double *z){
    GetSZByPoint(agc,PointP.Lat,PointP.Lon,Point.Lat,Point.Lon,s,z);
}
//-----------------------------------------------------------------------------


