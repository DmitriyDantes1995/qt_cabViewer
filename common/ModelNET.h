/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelNET.h                                                        |
| Copyright (c) Russian Avionics, 2006-10                                      |
| Last change 05.05.2010                                                       |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************|
| UDP socket for data exchange between services and models                     |
|******************************************************************************/

#ifndef ModelNETH
#define ModelNETH

#include <windows.h>
#include <alloc.h>
#include <stdlib.h>
#include <winsock.h>
#include <ipexport.h>
#include <icmpapi.h>
#include <stdio.h>

#pragma link "Iphlpapi.lib"

#pragma pack(push, 1)

typedef void (*FDgcallback)(void *AOwner, void *buf,unsigned long size);
typedef void (*FDgXcallback)(void *AOwner, void *buf,unsigned long size, void *userdata);
typedef void (*FPingCallback)(void *AOwner, DWORD ip, bool status);

#define  LOCAL_HOST                     0x0100007F

#define SIZE_BUFFER_DEFAULT             4000L
#define TYPE_PROTO_BROADCAST            1L

//Cdgnet::FType
#define TYPE_PROTO_UDP					4L
#define TYPE_PROTO_UDP_BROADCAST		5L

#define MAX_ADDRESS_TO_PING				255

struct socketbuffer{
 char *buf;
 unsigned long size;
 unsigned long offset;
 socketbuffer(){buf = NULL;size = 0;offset = 0;};
 void destroy(){if(buf)free(buf);memset(this,0,sizeof(socketbuffer));}
};

struct SPacketHeader{
	char head[2];
	unsigned long size;
//+++++++++++++++++++++++++++++++++++
	DWORD	from;
//+++++++++++++++++++++++++++++++++++
};

class CPing;
class CICMP
{
private:
		HANDLE                     m_hICMP;
		UINT		               FPingCount;
		CPing                      *pPing[MAX_ADDRESS_TO_PING];
		void					   Destroy();
		static int                 FObjectCnt;
friend CPing;
public:
		CICMP();
		virtual ~CICMP();
		bool Ping( void *AOwner, FPingCallback f, LPVOID IP, DWORD SizeIP, DWORD Timeout );
		bool Ping( void *AOwner, FPingCallback f, DWORD IP, DWORD Timeout );
		bool Ping( void *AOwner, FPingCallback f, char far *sIP, DWORD Timeout );
};

class CPing
{
private:
		void 					   *FOwner;
		FPingCallback              userfunc;
		HANDLE                     m_hThread, m_hPing;
		DWORD		               dwThreadId;
		DWORD                      IPaddr;
		ICMP_ECHO_REPLY	   		   FReplyBuffer[MAX_ADDRESS_TO_PING];
		DWORD 					   FTimeout;// 1000ms
		void 					   Destroy();
		void 					   SetCallBack(FPingCallback f){userfunc = f;};
		CPing(void *AOwner,FPingCallback f,HANDLE h);
		virtual ~CPing();
		void SetTimeout( DWORD Timeout ){FTimeout = Timeout;};
		bool Ping( DWORD IP, DWORD Timeout );
		bool Ping( char far *sIP, DWORD Timeout ){return Ping( inet_addr(sIP), Timeout );};
		bool Ping( DWORD IP ){return Ping( IP, FTimeout );};
friend CICMP;
public:
		void Exec();
};

class Cdgnet
{
private:
		int 					   Send(char *buf,int sizebuf);
		void 					   *FOwner;
		int                        m_hSocket;
		unsigned int               m_Port,m_AddrFamily,m_TypeSock,m_TypeProto,FProto;
		socketbuffer               readbuf,sendbuf;
		HANDLE                     m_hThread;
		unsigned long              dwThreadId, IPaddr;
		fd_set                     ReadSocket;
		FDgcallback                userfunc;
		FDgXcallback               userfuncX;
		SPacketHeader			   FPacketHeader;
		sockaddr_in 			   psa_send,psa_recv;
		static CRITICAL_SECTION    UDPCritSect;
		static int                 FObjectCnt;
		void 					   *pUserData;
public:
		Cdgnet( void *AOwner, unsigned char typeproto, unsigned int port, FDgcallback f, DWORD ip );
		Cdgnet( void *AOwner, unsigned char typeproto, unsigned int port, FDgXcallback f, DWORD ip, void *userdata );
		virtual ~Cdgnet();
		bool 	Create();
		void 	Destroy();
		void 	SetPort(unsigned int port){m_Port = port;};
		int  	Sendto( char far *sIP, unsigned long port, char *buf, int size );
		int  	Sendto( DWORD IP, unsigned long port, char *buf, int size );
		int  	Sendall(unsigned long port,char *buf,int size);
		int     SendallSubnet( unsigned long port, char *buf, int size );
		bool 	Exec();
		void 	SetCallBack(FDgcallback f){userfunc = f;};
		void 	SetCallBack(FDgXcallback f){userfuncX = f;};
        bool    CheckCompatibleSubNet(DWORD ip, DWORD mask);
		unsigned long from_ip;
		bool          th_flag;		
};

#pragma pack(pop)
#endif
