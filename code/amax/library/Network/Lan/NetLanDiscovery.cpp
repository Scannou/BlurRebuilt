#include "stdafx.h"
#include <Core/Core.h>
#include "../Misc/NetVersion.h"
#include "../Misc/NetDebug.h"
#include "../Misc/NetDefines.h"
#include <Network/Network.h>
#include "NetLanDiscovery.h"
#if defined ( PLATFORM_PC )
#include <Iphlpapi.h>	// [Blur2PC] the adapters' broadcast addresses
#endif

#if defined ( RACER_NET_OPTIMIZE_OFF )
	#pragma optimize( "", off )
#endif

#ifndef CFG_GOLD
	DEBUG_ENUM(eNetBuildVersion)
	DE_OPTION(eNetBuildVersion_Master,			"Master")
	DE_OPTION(eNetBuildVersion_BizarreQA,		"BizarreQA")
	DE_OPTION(eNetBuildVersion_BizarreMpBalancer,"BizarreMpBalancer")
	DE_OPTION(eNetBuildVersion_ActivisionQA,	"ActivisionQA")
	DE_OPTION(eNetBuildVersion_2010Testing,		"2010MP")
	DE_OPTION(eNetBuildVersion_BCMpSession,		"BCMpSession")
	DE_OPTION(eNetBuildVersion_GamesComSysLink,	"GamesComSysLink")
	DE_OPTION(eNetBuildVersion_Misc1,			"Misc1")
	DE_OPTION(eNetBuildVersion_Misc2,			"Misc2")
	END_DEBUG_ENUM
#endif

namespace RacerNet
{

#if defined ( PLATFORM_PC )
	// [Blur2PC] Not retail: Windows sends a broadcast to 255.255.255.255 out of one network adapter only (the one with
	// the best route), so on a PC with several adapters (VPN, virtual machine, Wi-Fi and Ethernet) the search could
	// leave through the wrong one and find no LAN games. Enumerate also sends the request to every adapter's own
	// subnet broadcast address, which routing sends out of that adapter.
	static U32 ParseIPv4(const char* pText)
	{
		unsigned a = 0, b = 0, c = 0, d = 0;
		if (sscanf_s(pText, "%u.%u.%u.%u", &a, &b, &c, &d) != 4 || a > 255 || b > 255 || c > 255 || d > 255)
			return 0;
		return (a << 24) | (b << 16) | (c << 8) | d;
	}

	static void SendToEveryAdapter(bdSocket& socket, const void* pData, const U32 size)
	{
		ULONG bufferSize = 0;
		if (GetAdaptersInfo(NULL, &bufferSize) != ERROR_BUFFER_OVERFLOW || bufferSize == 0)
			return;
		U8* pBuffer = new U8[bufferSize];
		PIP_ADAPTER_INFO pAdapter = reinterpret_cast<PIP_ADAPTER_INFO>(pBuffer);
		if (GetAdaptersInfo(pAdapter, &bufferSize) == ERROR_SUCCESS)
		{
			U32 sent[32];
			U32 sentCount = 0;
			for (; pAdapter; pAdapter = pAdapter->Next)
			{
				for (PIP_ADDR_STRING pIp = &pAdapter->IpAddressList; pIp; pIp = pIp->Next)
				{
					const U32 ip = ParseIPv4(pIp->IpAddress.String);
					const U32 mask = ParseIPv4(pIp->IpMask.String);
					if (ip == 0 || mask == 0 || mask == 0xffffffff)
						continue;
					const U32 broadcast = ip | ~mask;
					bool already = false;
					for (U32 i = 0; i < sentCount; i++)
						already = already || sent[i] == broadcast;
					if (already || sentCount == 32)
						continue;
					sent[sentCount++] = broadcast;

					char text[16];
					sprintf_s(text, "%u.%u.%u.%u", (broadcast >> 24) & 0xff, (broadcast >> 16) & 0xff, (broadcast >> 8) & 0xff, broadcast & 0xff);
					const bdAddr address(bdInetAddr(text), AMAX_LAN_DISCOVERY_PORT);
					socket.sendTo(address, pData, size);
				}
			}
		}
		delete [] pBuffer;
	}

	// [Blur2PC] Not retail: a host advertises up to BD_MAX_LOCAL_ADDRS (3) of its addresses, in adapter order, so a
	// host with several adapters may leave out the one on the LAN. The address its reply came from reaches it, so it
	// goes first in the reply's common address (each local address: 4 address bytes, then 2 port bytes).
	static void PreferReplyAddress(LanDiscoveryReply& reply, const bdAddr& from)
	{
		const U32 entry = BD_ADDR_SIZE;
		bdUByte8 ip[BD_INET_ADDR_SIZE];
		bdUInt offset = 0;
		if (!from.getAddress().serialize(ip, sizeof(ip), 0, offset))
			return;
		U8* pLocal = reply.m_HostCommonAddress;
		for (U32 i = 0; i < BD_MAX_LOCAL_ADDRS; i++)
			if (memcmp(pLocal + i * entry, ip, sizeof(ip)) == 0)
				return;	// already advertised
		// the port is the host's game port, the same for every local address
		bdUByte8 first[BD_ADDR_SIZE];
		memcpy(first, pLocal, entry);
		memcpy(first, ip, sizeof(ip));
		memmove(pLocal + entry, pLocal, (BD_MAX_LOCAL_ADDRS - 1) * entry);
		memcpy(pLocal, first, entry);
	}
#endif

#ifndef CFG_GOLD
	Debug::Enum<eNetBuildVersion> NET_PACKET_VERSION("Network.BuildVersionToJoin", eNetBuildVersion_Master, Debug::Persist());
#endif

	C_LanDiscoveryManager::C_LanDiscoveryManager() :	m_Initialised(false), m_Advertising(false), m_Enumerating(false), m_TitleId(0), 
														m_AdvertisedNumSlotsOpen(0), m_AdvertisedMaxSlots(0), m_AdvertisedConsoleId(0),
														m_pEnumeratedSessions(NULL)
	{
		for(U32 i=0; i<BD_COMMON_ADDR_SERIALIZED_SIZE; i++) 
			m_AdvertisedCommonAddress[i] = 0;
	}

	C_LanDiscoveryManager::~C_LanDiscoveryManager()
	{
		Shutdown();
	}

	bool C_LanDiscoveryManager::Initialise(const U32 titleId)
	{
		if (m_Initialised)
			return true;

		// create a broadcast socket.
		if (m_Socket.create(false, true))
		{
			const bdAddr bindAddr(bdInetAddr::Any(), AMAX_LAN_DISCOVERY_PORT);
			if (m_Socket.bind(bindAddr))
			{
				m_TitleId = htonl(titleId);
				m_Initialised = true;
			}
			else
			{
				LOGWARN(g_Log, "C_LanDiscoveryManager::Initialise() - unable to bind lan discovery socket.");
				Shutdown();
			}
		}

		return m_Initialised;
	}

	void C_LanDiscoveryManager::Shutdown()
	{
		if (m_pEnumeratedSessions)
			delete m_pEnumeratedSessions;
		m_pEnumeratedSessions = NULL;

		m_Initialised = false;
		m_Enumerating = false;
		m_Advertising = false;
		m_TitleId = 0;
		m_EnumerateTimer.Stop();
		if (m_Socket.getHandle() != BD_INVALID_SOCKET_HANDLE)
			m_Socket.close();
	}

	bool C_LanDiscoveryManager::Advertise(const SysProfile::BaseProfile& host, const NetPlay::SessionSecurity& security, const U8* pCommonAddress, const U32 maxSlots, const U32 numSlotsOpen, const U64 consoleId, const NetRaceSettingsQos& raceQos)
	{
		if (!m_Initialised || NULL == pCommonAddress)
			return false;

		m_AdvertisedNumSlotsOpen = numSlotsOpen;
		m_AdvertisedMaxSlots = maxSlots;
		m_AdvertisedConsoleId = consoleId;
		m_AdvertisedHost = host;
		m_AdvertisedSecurity = security;
		m_RaceSettingsQos = raceQos;
		m_Advertising = true;

		for(U32 i=0; i<BD_COMMON_ADDR_SERIALIZED_SIZE; i++) 
			m_AdvertisedCommonAddress[i] = pCommonAddress[i];

		return true;
	}

	void C_LanDiscoveryManager::UnAdvertise(void)
	{
		if (!m_Initialised)
			return;

		m_Advertising = false;
		m_AdvertisedNumSlotsOpen = 0;
		m_AdvertisedMaxSlots = 0;
		m_AdvertisedConsoleId = 0;

		for(U32 i=0; i<BD_COMMON_ADDR_SERIALIZED_SIZE; i++) 
			m_AdvertisedCommonAddress[i] = 0;
	}

	bool C_LanDiscoveryManager::Enumerate( const U32 numToJoin )
	{
		if (!m_Initialised || 0 == numToJoin)
			return false;

		m_Enumerating = false;
		if (m_pEnumeratedSessions)
			m_pEnumeratedSessions->Clear();
		else
		{
			m_pEnumeratedSessions = new LanDiscoveryReplies;
			if (NULL == m_pEnumeratedSessions)
				return false;
		}

		// generate a nonce..
		m_EnumerateNonce.Create();

		// send request broadcast.
		LanDiscoveryRequest req;
		req.m_PacketVersion		= htonl(NET_PACKET_VERSION);
		req.m_TitleId			= m_TitleId;
		req.m_PacketType		= eLanDiscoveryPacketType_Request;	
		req.m_Nonce				= m_EnumerateNonce;
		req.m_NumPlayersToJoin	= numToJoin;

		// broadcast this packet..
		const bdAddr bcAddr(bdInetAddr::Broadcast(), AMAX_LAN_DISCOVERY_PORT);
		const S32 sendResult = m_Socket.sendTo(bcAddr , &req, sizeof(req));
#if defined ( PLATFORM_PC )
		SendToEveryAdapter(m_Socket, &req, sizeof(req));	// [Blur2PC]
#endif

		m_Enumerating = true;
		m_EnumerateTimer.Start();

		return true;
	}

	bool C_LanDiscoveryManager::IsEnumerating(void)
	{
		if (!m_Initialised)
			return false;
		return m_Enumerating;
	}

	U32 C_LanDiscoveryManager::NumEnumerated(void) const
	{
		if (!m_Initialised || m_Enumerating || NULL == m_pEnumeratedSessions)
			return 0;
		return static_cast <U32> (m_pEnumeratedSessions->Size());
	}

	bool C_LanDiscoveryManager::GetEnumeratedSesionData(const U32 sessionIndex, LanDiscoveryReply& sessionData)
	{
		if (!m_Initialised || m_Enumerating || NULL == m_pEnumeratedSessions)
			return false; // no sesions to return at this time.

		if (sessionIndex >= (U32)m_pEnumeratedSessions->Size())
		{
			LOGERROR(NetPlay::g_Log, "C_LanDiscoveryManager::GetEnumeratedSesionData() - trying to access enumerated lan session that doesn't exist!");
			return false;
		}

		sessionData = (*m_pEnumeratedSessions)[sessionIndex];
		return true;
	}

	void C_LanDiscoveryManager::DestroyEnumerated(void)
	{
		if (!m_Initialised)
			return;
		m_Enumerating = false;
		m_EnumerateTimer.Stop();
		if (m_pEnumeratedSessions)
			delete m_pEnumeratedSessions;
		m_pEnumeratedSessions = NULL;
	}

	void C_LanDiscoveryManager::Poll(void)
	{
		if (!m_Initialised)
			return;

		if (m_Socket.getHandle() == BD_INVALID_SOCKET_HANDLE)
			return;

		bdAddr from;
		bdUByte8 data[BD_MAX_DATAGRAM_SIZE];
		S32 received =  -1;
		do
		{
			received = m_Socket.receiveFrom(from, data, BD_MAX_DATAGRAM_SIZE);
			const S32 minPackstSize = sizeof(LanDiscoveryHeader); 
			if (received > minPackstSize)
			{
				LanDiscoveryHeader* pHdr = reinterpret_cast<LanDiscoveryHeader*> (data);
			
				// m_TitleId if is already stored in network byte order.	
				if (pHdr->m_TitleId == m_TitleId) 
				{
					// overwrite to put the header variables back into the correct format for this platform
					// game logic will need to reference the packet version before attemptting to join.
					pHdr->m_PacketVersion = ntohl(pHdr->m_PacketVersion);
					pHdr->m_TitleId = ntohl(pHdr->m_TitleId);

						// if we get here then this packet is for our game and platform.
					if (pHdr->m_PacketType == eLanDiscoveryPacketType_Request) 
					{
						if (m_Advertising)
						{
							if (received == sizeof(LanDiscoveryRequest))
							{
								const LanDiscoveryRequest* pReq = reinterpret_cast<LanDiscoveryRequest*> (data);
								if ( m_AdvertisedNumSlotsOpen >= pReq->m_NumPlayersToJoin ) // TODO_MP_SYSLINK
								{
									LanDiscoveryReply reply;
									reply.m_PacketVersion	= htonl(NET_PACKET_VERSION);
									reply.m_TitleId			= m_TitleId;
									reply.m_PacketType		= eLanDiscoveryPacketType_Reply;	
									reply.m_Nonce			= pReq->m_Nonce;

									reply.m_ConsoleId		= m_AdvertisedConsoleId;
									reply.m_HostProfile		= m_AdvertisedHost;
									reply.m_SessionSecurity	= m_AdvertisedSecurity;
									reply.m_RaceQos			= m_RaceSettingsQos;
									reply.m_MaxSlots		= m_AdvertisedMaxSlots;
									reply.m_SlotsTaken		= m_AdvertisedMaxSlots - m_AdvertisedNumSlotsOpen;

									for(U32 i=0; i<BD_COMMON_ADDR_SERIALIZED_SIZE; i++) 
										reply.m_HostCommonAddress[i] = m_AdvertisedCommonAddress[i];

									// send packet back..
									const S32 sendResult = m_Socket.sendTo(from , &reply, sizeof(reply));
								}
							}
						}
					}
					else if (pHdr->m_PacketType == eLanDiscoveryPacketType_Reply)
					{
						if (m_Enumerating)
						{
							if (received == sizeof(LanDiscoveryReply))
							{
								const LanDiscoveryReply* pReply = reinterpret_cast<LanDiscoveryReply*> (data);
								if (pReply->m_Nonce == m_EnumerateNonce)
								{
									// woot a reply to our original enumeration request.
									if (m_pEnumeratedSessions && m_pEnumeratedSessions->Size() != m_pEnumeratedSessions->Capacity())
									{
#if defined ( PLATFORM_PC )
										// [Blur2PC] the request now goes out of every adapter, so a host can
										// answer more than once: keep one entry per hosted session
										bool known = false;
										for (S32 i = 0; i < m_pEnumeratedSessions->Size(); i++)
											known = known || memcmp(&(*m_pEnumeratedSessions)[i].m_SessionSecurity,
												&pReply->m_SessionSecurity, sizeof(pReply->m_SessionSecurity)) == 0;
										if (known)
											continue;
										LanDiscoveryReply reply = *pReply;
										PreferReplyAddress(reply, from);
										m_pEnumeratedSessions->PushBack(reply);
#else
										m_pEnumeratedSessions->PushBack(*pReply);
#endif
									}
								}
							}
						}
					}
				}
			}
		}while (received > 0);

		// stop enumerating after a set time period.
		if (m_Enumerating)
		{
			if (m_EnumerateTimer.ElapsedTimeInSeconds() >= 2.0f)
			{
				m_EnumerateTimer.Stop();
				m_Enumerating = false;
			}
		}
	}

}

#if defined ( RACER_NET_OPTIMIZE_OFF )
	#pragma optimize( "", on )
#endif
