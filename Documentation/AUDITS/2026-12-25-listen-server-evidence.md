# Multiplayer evidence — listen server + client (2026-12-25)

Command (server):
  LivingFrontier.exe "LandingBasin?Listen" -nullrhi -NoSound -Unattended -port=7777 -stdout -FullStdOutLogOutput
Command (client):
  LivingFrontier.exe "127.0.0.1" -nullrhi -NoSound -Unattended -stdout -FullStdOutLogOutput

## Server log (net lines)
    [2026.12.25-05.02.56:519][  0]LogNetVersion: Set ProjectVersion to 1.0.0.0. Version Checksum will be recalculated on next use.
    [2026.12.25-05.02.56:562][  0]LogGlobalStatus: UEngine::Browse Started Browse: "/Game/Maps/LandingBasin?Name=Player?Listen"
    [2026.12.25-05.02.56:562][  0]LogNet: Browse: /Game/Maps/LandingBasin?Name=Player?Listen
    [2026.12.25-05.02.56:578][  0]LogNet: ReplicationDriverClass is null! Not using ReplicationDriver.
    [2026.12.25-05.02.56:578][  0]LogNetCore: DDoS detection status: detection enabled: 0 analytics enabled: 0
    [2026.12.25-05.02.56:578][  0]LogNet: InitBase GameNetDriver (NetDriverDefinition GameNetDriver) using replication model Generic
    [2026.12.25-05.02.56:581][  0]LogNet: Created socket for bind address: 0.0.0.0:7777
    [2026.12.25-05.02.56:581][  0]LogNet: Name:GameNetDriver Def:GameNetDriver IpNetDriver_2147482442 IpNetDriver listening on port 7777
    [2026.12.25-05.03.50:077][367]LogNet: NotifyAcceptingConnection accepted from: 127.0.0.1:57802
    [2026.12.25-05.03.50:077][367]LogNetVersion: LivingFrontier 1.0.0.0, NetCL: 47537391, EngineNetworkVersion: 43, GameNetworkVersion: 0 (Checksum: 3171696917)
    [2026.12.25-05.03.50:077][368]LogNet: NotifyAcceptingConnection accepted from: 127.0.0.1:57802
    [2026.12.25-05.03.50:078][368]LogNet: Server accepting post-challenge connection from: 127.0.0.1:57802
    [2026.12.25-05.03.50:078][368]LogNet: IpConnection_2147482062 setting maximum channels to: 32767
    [2026.12.25-05.03.50:078][368]LogNet: NotifyAcceptedConnection: Name: LandingBasin, TimeStamp: 12/25/26 10:33:50, [UNetConnection] RemoteAddr: 127.0.0.1:57802, Name: IpConnection_2147482062, Driver: Name:GameNetDriver Def:GameNetDriver IpNetDriver_2147482442, IsServer: YES, PC: NULL, Owner: NULL, UniqueId: INVALID
    [2026.12.25-05.03.50:078][368]LogNet: AddClientConnection: Added client connection: [UNetConnection] RemoteAddr: 127.0.0.1:57802, Name: IpConnection_2147482062, Driver: Name:GameNetDriver Def:GameNetDriver IpNetDriver_2147482442, IsServer: YES, PC: NULL, Owner: NULL, UniqueId: INVALID
    [2026.12.25-05.03.50:078][368]LogNet: NotifyAcceptingChannel Control 0 server World /Game/Maps/LandingBasin.LandingBasin: Accepted
    [2026.12.25-05.03.50:078][368]LogNet: Remote platform little endian=1
    [2026.12.25-05.03.50:078][368]LogNet: This platform little endian=1
    [2026.12.25-05.03.50:079][369]LogNet: Login request: ?Name=Krishna-943796464D91365BE644E09FFBD6D852 userId: NULL:Krishna-943796464D91365BE644E09FFBD6D852 platform: NULL
    [2026.12.25-05.03.50:090][385]LogNet: Client netspeed is 100000
    [2026.12.25-05.03.50:090][385]LogNet: Join request: /Game/Maps/LandingBasin?Name=Krishna-943796464D91365BE644E09FFBD6D852?SplitscreenCount=1
    [2026.12.25-05.03.50:093][385]LogNet: Join succeeded: Krishna-943796464D91

## Client log (net lines)
    [2026.12.25-05.03.49:038][  0]LogNetVersion: Set ProjectVersion to 1.0.0.0. Version Checksum will be recalculated on next use.
    [2026.12.25-05.03.49:070][  0]LogGlobalStatus: UEngine::Browse Started Browse: "127.0.0.1/Game/Maps/LandingBasin?Name=Player"
    [2026.12.25-05.03.49:070][  0]LogNet: Browse: 127.0.0.1/Game/Maps/LandingBasin?Name=Player
    [2026.12.25-05.03.49:070][  0]LogNet: InitBase PendingNetDriver (NetDriverDefinition GameNetDriver) using replication model Generic
    [2026.12.25-05.03.49:071][  0]LogNet: Created socket for bind address: 0.0.0.0:0
    [2026.12.25-05.03.49:072][  0]LogNet: IpConnection_2147482424 setting maximum channels to: 32767
    [2026.12.25-05.03.49:072][  0]LogNet: Game client on port 7777, rate 100000
    [2026.12.25-05.03.49:072][  0]LogNetVersion: LivingFrontier 1.0.0.0, NetCL: 47537391, EngineNetworkVersion: 43, GameNetworkVersion: 0 (Checksum: 3171696917)
    [2026.12.25-05.03.50:078][942]LogNet: UPendingNetGame::SendInitialJoin: Sending hello. [UNetConnection] RemoteAddr: 127.0.0.1:7777, Name: IpConnection_2147482424, Driver: Name:PendingNetDriver Def:GameNetDriver IpNetDriver_2147482487, IsServer: NO, PC: NULL, Owner: NULL, UniqueId: INVALID
    [2026.12.25-05.03.50:080][949]LogNet: Welcomed by server (Level: /Game/Maps/LandingBasin, Game: /Script/LFGameplay.LivingFrontierGameMode)

## Observed client-side duplicate spawn (defect to fix)
    [2026.12.25-05.03.50:169][  5]LogLFAI: Display: LFGrazer spawned at X=-843.832 Y=-2846.815 Z=125.000
    [2026.12.25-05.03.50:170][  5]LogLFAI: Display: LFGrazer spawned at X=-1375.940 Y=2238.120 Z=125.000
    [2026.12.25-05.03.50:170][  5]LogLFAI: Display: LFGrazer spawned at X=5716.250 Y=-1501.370 Z=125.000
    [2026.12.25-05.03.50:170][  5]LogLFAI: Display: LFGrazer spawned at X=-843.830 Y=-2846.810 Z=125.000
    [2026.12.25-05.03.50:171][  5]LogLFAI: Display: LFGrazer spawned at X=-4443.060 Y=-2498.370 Z=125.000
