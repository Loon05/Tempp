# SPEC - LinkLib (PurServer / C2Client / C2Hub) cho C2_RADARSIM
Nguon: `docs/ref/INTEROP_AGREEMENT.md`, `DECISIONS.md` (C-01..C-12, Q-xx), hanh vi mau `src/TestScr`, `docs/ref/C2Center_khung`.
Ngay 30/11/2026 (bo sung muc 8 dong bo gio cung ngay). Test-first: `src/LinkTests` (56 test goc + test dong bo gio muc 8). API: `src/LinkLib/include/link/*.h` (stub `src/LinkLib/src/*.cpp` tra rong).

## 1. Pham vi va quy uoc chung
- `src/LinkLib`: static lib, C++14, Win32, khong MFC/UI, Winsock + `std::thread`, namespace `lnk`. Header cong khai KHONG include `ast/*`; ben trong dung AsterixLib (KHONG doi).
- UDP unicast, CAT-061 (ket noi/dich vu), CAT-062 (quy dao), CAT-063 (trang thai). Big-endian. Time = gio dia phuong, don vi 1/128 s (C-05).
- **timeScale**: moi khoang thoi gian giao thuc (keep-alive 60s, CAT-063 60s, timeout 180s, ngat 10s, retry 60/300s, khoi 1s, chu ky cap nhat 5s) chia cho timeScale; mac dinh 1.
- Moi socket UDP bat `SIO_UDP_CONNRESET=FALSE`: ICMP port-unreachable (WSAECONNRESET 10054) KHONG duoc lam chet socket/thread.
- Server/client bind INADDR_ANY khi `bindIp` rong; IP la tham so cau hinh. IPv4 kiem nghiem (`ParseIPv4`, C-09).
- Moi thread dung duoc (`Stop`/destructor join); API doc (Snapshot, State, Links...) thread-safe.
- **IClock do nguoi goi so huu; phai song lau hon `PurServer`/`C2Client`/`C2Hub` dung no (ke ca sau `Stop()`/destructor); LinkLib khong giu/destroy clock.**

## 2. PurServer (radar)
- SRV-01 `Start(cfg, source, ev, pk)`: bind cong yeu cau `requestPort` (mac dinh 8000); false neu `bindIp` sai, source null, cong bi chiem (`LastError()`); `Stop()` nha cong, goi lai an toan, Start lai duoc.
- SRV-02 REQ_CONNECT hop le tren cong yeu cau -> cap phien id nho nhat 1..10 (cong `requestPort+id`), gui **ACK_CONNECT tu cong phien** (C-11): I061/010 = SAC, SIC(=stationId) tu cau hinh, I061/045 AVN=1, time hop le. Disconnect giai phong id (tai su dung).
- SRV-03 UID khong thuoc `allowedUids` (mac dinh {1,2,3,4}; 0,5,20,255 bi tu choi) -> **REJ_CONNECT tu cong yeu cau**, nature=2, code=1. `allowedUids` cau hinh duoc.
- SRV-04 Het phien (`maxSessions`<=10) -> REJ_CONNECT code=2 tu cong yeu cau; sau khi 1 phien giai phong, nguoi moi nhan lai id do.
- SRV-05 Khoa phien = (UID, IP). REQ_CONNECT cung (UID, IP) tu cong khac = **lam moi** (nhu TestScr): van 1 phien, ACK lai tu cung cong phien, `clientPort` doi theo goi moi nhat. Khac IP hoac khac UID = phien moi.
- SRV-06 Keep-alive = REQ_CONNECT nhan tren cong phien HOAC cong yeu cau, dat lai bo dem 180 s. **Doi (muc 8, CLK-11):** REQ_CONNECT tren cong phien cung duoc tra ACK_CONNECT (tu cong phien, mang gio radar) de client lam mau 2 chieu; khong doi phien.
- SRV-06 Het 180 s khong nhan gi tu center -> dong phien (giai phong cong/id), `Sessions()` giam.
- SRV-07 DEF_SERVICE(SID=2) -> ACK_SERVICE (tu cong phien, SID=2) va bat dau gui CAT-062. SID khac (0,1,3,4,99) -> REJ_SERVICE nature=0 code=1, khong gui quy dao. (Chi SID=2, C-06.)
- SRV-08 DEF_SERVICE/TER_SERVICE/REQ_DISCONN khi chua co phien (goi vao cong yeu cau hoac cong phien chua cap): bo qua im lang (nhu TestScr), khong sap.
- SRV-09 TER_SERVICE -> ACK_TERSERV, ngung CAT-062 cho phien do (CAT-063 van gui); DEF_SERVICE lai -> gui lai moi quy dao voi TSB. REQ_DISCONN -> ACK_DISCONN, dong phien, khong gui them gi.
- SRV-10 CAT-063 (type 1, SAC/SIC, SID=2, NOGO=0, OVL=0) moi 60 s/scale tren **moi phien** (ke ca chua co dich vu), tu cong phien.
- SRV-11 CAT-062 byte chinh xac. Moi ban ghi: FSPEC FRN 1,3,4,5,(8 neu hasAlt),(11 neu hasVel),16,(26 neu hasTq); I062/010 = SAC,SIC cau hinh; I062/040 = TN & 0x0FFF; I062/080 4 octet: octet1 = MRH=1,SRC=2 (0x29), octet2 = SIM=1 (+TSB=1 neu NEW) => 0xA1 (NEW) / 0x81 (UPD), octet3 = FRI/FOE=3 (0x61), octet4 = Group=1 | (type&0x0F)<<1; FRN 26 = tq. Quy dao moi/dang ky lai = NEW (TSB), sau do UPD. Quy dao bi `Remove` (da gui NEW cho phien do) -> **1 khoi rieng**, 1 ban ghi, TSE=1, Track Status 3 octet (A1 C1 60), **gui 2 lan** (`tseRepeat`=2; khoi thu 2 la khoi RIENG khac, gui sau 1 s/scale va mang gio gui moi; HUY lan 2 neu TN do duoc `Upsert` lai truoc do); khong con ban ghi TN do sau TSE. Moi ban ghi mang I062/070 = gio local radar luc tinh vi tri (muc 8). Ban ghi sap theo TN tang dan; so sanh byte voi `REC_A_NEW/REC_A_UPD/REC_B_NEW/Block062Term` (tinh tay, doi chung AsterixLib bang RAW-01).
- SRV-12 <=20 ban ghi/khoi, 1 khoi/s (1 s/scale); 45 quy dao moi -> khoi 20,20,5 cach ~1 s; moi quy dao NEW dung 1 lan trong dot dau.
- SRV-13 Moi quy dao duoc gui lai (UPD) moi `trackUpdatePeriodSec` (5 s)/scale, mang gia tri hien tai cua nguon; 1 khoi khong lap TN; chi ban ghi dau co TSB.
- SRV-14 Phien moi (hoac dang ky lai) nhan DU MOI quy dao hien co voi TSB (nhieu khoi neu >20); phien cu chi nhan UPD.
- SRV-15 Gia tri trong 1 LSB: lat/lon 180/2^23 (sai so <= LSB/2, ke ca am, +-90), alt LSB 2 m, toc do LSB 0.1 m/s (toi da 6553.5), heading LSB 360/2^16, type 0..15, tq 0..255; truong khong co (`hasAlt/hasVel/hasTq=false`) -> bo khoi ban ghi.
- SRV-16 Goi rac (rong, 1 byte, cut, LEN sai, FSPEC hong, type la, CAT khac, ngau nhien 1400 B, 65000 B) tren ca cong yeu cau va cong phien: khong sap, tinh `Stats().rxBad`, phien khac van binh thuong.
- SRV-17 Client dong dot ngot (ICMP 10054): server van gui cho phien khac; (UID, IP) cu ket noi lai duoc.
- SRV-18 Nguon quy dao (`TrackStore`) bi Upsert/Remove tu thread khac khi server dang chay: khong sap, va khi nguon im, bo nhin cua client (NEW/UPD/TSE) == `Snapshot()` cua nguon.
- SRV-19 Tren cong phien chi nhan tu IP cua phien; goi tu IP la bi bo qua (khong tra loi, khong doi trang thai).
- SRV-20 `EventLog`/`PacketLog`: ghi Rx REQ_CONNECT va Tx ACK (ip/cong doi tac, nguyen byte); `Stats()` dem.

## 3. C2Client (1 lien ket)
- CLI-01 Start: mo socket rieng, gui REQ_CONNECT ngay toi `radarIp:radarPort` (`3D 00 09 A8 11 uid t t t`). Nhan ACK_CONNECT (tu cong phien) -> `RemotePort()`=cong phien, hoc SAC/SIC, **tu gui DEF_SERVICE(SID=2) toi cong phien**; ACK_SERVICE -> `LINK_STREAMING`. Trang thai: CONNECTING -> SESSION -> STREAMING.
- CLI-02 `localPort`=0 tu cap (`LocalPort()` = cong radar thay), hoac co dinh; trung cong -> Start false.
- CLI-03 CAT-062 nhan: NEW/UPD ghi `TrackTable(linkId, TN)` voi gia tri giai ma (trong LSB), SAC/SIC tu ban ghi; TSE xoa; goi trung lap/TSE cho TN khong co khong anh huong.
- CLI-04 Chi nhan goi tu `radarIp` va dung cong: truoc ACK = cong yeu cau (REJ) hoac cong phien `base+1..base+10` (ACK); sau ACK = CHI cong phien. Moi goi khac (IP la, cong la, cong yeu cau sau ACK) bi bo, `rxIgnored` tang.
- CLI-05 REJ_CONNECT hoac khong tra loi -> van CONNECTING, thu lai theo C-08: `RetryDelaySec(n)` = 0, 60, 60, roi 300 (chia scale): gui luc 0, +60, +120, +420, +720...
- CLI-06 Radar chua chay (ICMP) -> socket khong chet, tiep tuc thu theo lich; radar len sau -> noi duoc o lan thu ke tiep.
- CLI-07 Keep-alive: REQ_CONNECT toi **cong phien** moi 60 s/scale (khong gui toi cong yeu cau); nhan CAT-063 dem `rx063`.
- CLI-08 Khong nhan gi 180 s/scale -> **xoa track cua link do** (link khac nguyen), ve CONNECTING, ket noi lai ngay (`reconnects`++, attempt dem lai tu 0).
- CLI-09 `Stop()` ngat sach: TER_SERVICE -> (ACK_TERSERV | het 10 s/scale) -> REQ_DISCONN -> (ACK_DISCONN | het 10 s/scale) -> dong, xoa track link, `LINK_IDLE`. `Abort()` dong ngay.
- CLI-10 Goi rac/cut/trung (CAT la, LEN sai, FSPEC hong, khoi co 1 ban ghi dung + 1 ban ghi cut): **bo CA khoi** (khong ap dung 1 phan), `rxBad`++, khong sap, goi hop le sau do van nhan.
- CLI-11 REJ_SERVICE -> o lai `LINK_SESSION` (khong tu thu lai, giai doan 1); ACK_SERVICE den sau van chuyen STREAMING; ACK_CONNECT/ACK_SERVICE lap khong reset gi.
- CLI-12 Start false khi: bang quy dao null, `radarIp` rong/sai (1.2.3, 300.1.1.1), `radarPort`=0, `bindIp` sai, hoac dang chay.
- CLI-13 Log: PacketLog (linkId, Tx/Rx, ip/cong doi tac, byte) cho REQ_CONNECT, DEF_SERVICE, ACK_CONNECT, CAT-062; EventLog co su kien voi linkId.
- CLI-14 Radar bien mat roi quay lai (ICMP lien tuc): xoa track sau 180 s/scale, van gui thu lai, noi lai duoc khi radar song lai.
- CLI-15 `IClock` do nguoi goi so huu; phai song lau hon `PurServer`/`C2Client`/`C2Hub` dung no (ke ca sau `Stop()`/destructor); LinkLib khong giu/destroy clock.

## 4. C2Hub, bang quy dao, INI, log
- HUB-01 `AddRadar`: linkId 1,2,... khong tai dung; -1 neu IP sai, cong 0, trung (ip,port), hoac da du `MAX_LINKS`=32 (>=16). `RemoveRadar`, `SetEnabled`, `GetLink`, `Links()` (theo linkId). `Start` false neu `bindIp` sai.
- HUB-02 INI: `[Center] Uid BindIp TimeScale`; `[RadarN] Name Ip Port Enabled` (+ `LocalPort` tuy chon); UTF-8 byte nguyen; Save->Load->Save giong het.
- HUB-03 Load khoan dung: bo dong `;`/`#`, khoang trang quanh `=`, muc thieu Ip/Port sai/Ip sai bi bo, khuyet `Enabled`=1, `Name` mac dinh = ten muc, `Port` mac dinh 8000, TimeScale<=0 hoac sai -> 1.0, Uid ngoai 1..255 -> 2; danh so lai lien tuc; nap lai = thay the; file khong doc duoc -> false va giu cau hinh cu.
- STO-01..03 `TrackStore` (nguon): Upsert/Remove/Snapshot (sap TN), TN ngoai 1..4095 bi tu choi (false), thread-safe. STO-04 `TrackTable` khoa (linkId, TN): TN trung giua radar khong de nhau; `ClearLink` chi xoa link do.
- LOG-01/02 `EventLog` (500), `PacketLog` (5000) ring: day thi bo cu nhat, `TotalAdded`, copy nguyen byte, null/rong an toan, tieng Viet co dau giu nguyen.
- INT-01 3 radar that 18000/18100/18200 (TN 1..5 trung nhau): 15 dong dung gia tri, moi link socket rieng, remotePort = base+1; doi/xoa TN o 1 radar khong dung radar khac.
- INT-02 Radar chet: track của radar mất liên lạc bị dọn sau staleSec=45 (CLK-13), chậm nhất khi phiên timeout 180 s, link khac khong gian doan; radar song lai -> link do tro lai STREAMING.
- INT-03 Center chay truoc radar (CONNECTING, ICMP) -> radar len thi noi het. INT-04 2 center UID khac -> 2 phien; 1 center ngat sach -> con 1. INT-05 2 center cung UID -> 1 phien (lam moi).
- INT-06 16 radar 1 Hub: STREAMING het, 48 track, `Stop()` < 4 s (ngat dong thoi), moi server ve 0 phien, bang rong. INT-07 them/tat/bat/xoa luc chay; radar `Enabled=0` khong ket noi.
- INT-08 UID bi radar tu choi (REJ) -> CONNECTING, thu lai, event ghi. INT-09 `Packets()/Events()` cua Hub co Tx REQ_CONNECT va Rx CAT-062 theo linkId. INT-10 Start/Stop lap lai, Start lai duoc.
- RAW-01 Bang byte cung cua test (REQ/ACK/REJ/063/062 NEW/UPD/TSE) == ket qua `Encode*` cua AsterixLib (doi chung; phai xanh tu dau).

## 5. Truong RadarSim (`ast::Track` trong `src/RadarSim/Common/Asterix.h`) vs CAT-062 cua AsterixLib (`TrackRec`)
| RadarSim | Cho trong CAT-062 / `TrackRec` | Ket luan |
|---|---|---|
| tn (u16, 1..65535) | I062/040 **12 bit** (`& 0x0FFF`) | **Mat do hep**: TN>4095 khong mang duoc. LinkLib tu choi (`Upsert` false); RadarSim phai cap TN 1..4095 (`NextTn`). |
| lat, lon (do) | I062/105 WGS-84, LSB 180/2^23 | Co (RadarSim cu dung 2^25: do phan giai giam ~4 lan, ~2.4 m). |
| spd (m/s), hdg (do) | I062/180 polar 0.1 m/s, 360/2^16 | Co (spd <= 6553.5). |
| altM | I062/130 LSB 2 m | Co (luong tu hoa 2 m, +-65534 m). |
| type (0=Unknown 1=Fixed-wing 2=Heli 3=UAV) | Track Status octet 4 `tgtType` 4 bit (`tgtGroup` 3 bit co dinh 1) | Co, 0..15. |
| tq (0..15) | FRN 26 `hasTq/tq` 1 octet (AsterixLib, khong phai I062/500 chuan) | Co. |
| **iden** (<=8 ky tu) | `TrackRec` khong co; `Decode062` coi FRN 18..25 la `DS_BAD_FSPEC` (khong co I062/245) | **KHONG co cho** -> bi mat khi qua LinkLib; muon giu phai doi AsterixLib (ngoai pham vi). |
| msg New/Upd/Del | TSB / (khong TSB) / TSE (khoi rieng, chi TN+status 3 octet, khong vi tri) | Co. RadarSim gui Del 2 lan (`C2_DEL_REPEAT`), LinkLib gui 1 lan. |
| (khong co) | SIM=1, MRH=1, SRC=2, FRI/FOE=3, Group=1 | Dat mac dinh co dinh. |
Nhip: RadarSim 0.5 s + >=10 s/cung muc; LinkLib 1 khoi/s + chu ky cap nhat cau hinh (mac dinh 5 s) theo INTEROP. SAC/SIC RadarSim = `radar.ini` [Radar].

## 6. Ngoai pham vi
C2Center (UI, lam sau); sua AsterixLib; TCP; dich vu Plot/AIS/Weather (SID 1/3/4 -> REJ); CAT-063 NOGO/OVL that (luon 0), Jamming (Q-06); CAT-062 I062/245 (iden), I062/500 chuan; ma hoa/xac thuc; IPv6; Release-test thoi gian that (scale>1 de test); doi RadarSim sang LinkLib (viec sau, RadarSim chi can build nhu hien trang); khoang cach/toa do cuc cua radar (TrackSim).

## 7. Diem mo ho, mac dinh da chon (can director xac nhan)
1. UID hop le: INTEROP {1..4} vs TestScr 1..20 -> chon {1,2,3,4}, cau hinh duoc (**director da chot**).
2. TSE gui **2 lan** (2 khoi khac nhau) chong mat goi; C2 khu trung (HST-06) va tu xoa quy dao "ma" sau `staleSec`=45 (cau hinh, chia timeScale) (**director da chot**). 3. REJ_SERVICE echo SID da yeu cau (test chi kiem nature/code).
4. Tu choi/khong tra loi dung chung lich retry C-08; sau timeout 180 s ket noi lai NGAY (attempt=0).
5. Goi DEF_SERVICE khong co phien: im lang (khong REJ code 2).
6. Khoi CAT-062 loi bi bo ca khoi. 7. `Start()` Hub khi dang chay = true (khong lam gi).
8. Cong test: 16000..19999 (server 17000-17399, client 17500-17799, hub 18000-18499, 19000-19319); can 127.0.0.2/.11-.21 bind duoc (Windows co).
9. Thoi gian tong LinkTests muc tieu < 90 s (uoc ~80 s khi xanh); cac test thoi gian dung nguong rong (±~0.4 s) -> neu may tai nang co the flake.

## 8. Dong bo thoi gian radar -> C2 (bo sung 30/11/2026; nguoi dung da duyet)
Muc tieu: moi ban ghi quy dao mang gio LOCAL cua may radar (I062/070 = luc VI TRI duoc tinh, khong phai luc gui); C2 KHONG bo ban ghi vi lech gio, sap theo gio radar da hieu chinh. AsterixLib va khuon dang goi KHONG doi. Don vi: tick = 1/128 s (LSB 7.8125 ms); `TICKS_PER_DAY`=11059200; gio ms = double. API: `link/ClockSync.h`, `TrackHistory.h`, `Merge.h` (+ `TrackStore.h`, `PurServer.h`, `C2Client.h`, `C2Hub.h`). Test: `TestsClock.cpp` (CS_*), `TestsHistory.cpp` (HST_*, TBL_*, MRG_*), `TestsClockNet.cpp` (NET_*).

### 8.1 Dong ho tiem duoc (CLK-01)
`IClock::Now()` -> `Stamp{wallTicks, monoUs}`: `wallTicks` = gio tuong LOCAL tuyet doi (1/128 s, lien tuc qua nua dem; gio trong ngay = `wallTicks mod TICKS_PER_DAY`), `monoUs` = steady clock. `SystemClock()` doc gio dia phuong that. `PurConfig::clock`, `ClientConfig::clock`, `C2Hub::SetClock` (nullptr = `SystemClock()`). **RX stamp = `clock->Now()` lay NGAY SAU `recvfrom`**; khoang rtt/tuoi tinh bang `monoUs` (khong bi nhay gio tuong). Radar: ACK_CONNECT, CAT-063, TSE va ban ghi chua co gio (`LinkTrack::hasTime=false`) duoc dong dau `Now().wallTicks mod ngay` luc gui; ban ghi co `hasTime` giu nguyen `time128` cua nguon (luc tinh vi tri).
- So huu clock: **IClock do nguoi goi so huu; phai song lau hon `PurServer`/`C2Client`/`C2Hub` dung no (ke ca sau `Stop()`/destructor); LinkLib khong giu/destroy clock.**

### 8.2 ClockSync (lop thuan, 1/lien ket; `ClockSyncConfig` mac dinh trong header)
- CLK-02 Mau 2 chieu: `OnReqSent(t0)`, `OnAck(T, t3)`; `rtt = t3.mono - t0.mono`; `offset = T - (t0.wall + rtt/2)` mod 24 h, ket qua dua ve **[-12 h, +12 h)**; offset = radar - C2; `correctedTime = rawRadar - offset`. **Mo ho |offset| = 12 h:** +12 h va -12 h trung nhau mod 24 h; bo uoc luong co the tra +12 h hoac -12 h (test chi doi hoi |offset|=12h +-1 LSB, va gio hieu chinh dung mod 24 h).
- CLK-03 Ghep cap: ACK_CONNECT khong co ma giao dich -> **chi 1 REQ dang cho** (REQ moi thay REQ cu); ACK khong co REQ cho / REQ da ghep roi / (t3-t0) > `ackTimeoutMs` (3 s) / time >= TICKS_PER_DAY / khong nhat quan voi can duoi 1 chieu (dung sai cận dưới một chiều 2 LSB: offset2 + rtt/2 + 2 LSB < max(T-rx) 1 chieu) -> KHONG lam mau, `rejectedAcks`++. **Gioi han da biet:** ACK cua REQ cu den ngay sau REQ moi va CHUA co mau 1 chieu de doi chieu -> bi ghep nham, sai so <= khoang cach 2 REQ (1 s).
- CLK-04 Min-RTT trong cua so `windowMs`=600 s (monotonic): chon mau co chi phi = `rtt/2 + tuoi*driftPpm*1e-6` nho nhat (`driftPpm`=100) -> bam theo troi dong ho (+-50 ppm duoc theo kip khi mau moi ~60 s) ma van uu tien rtt nho. Mau het cua so bi bo; het mau 2 chieu -> ONEWAY.
- CLK-05 **Gioi han:** tre di/ve bat doi xung gay sai so = (dF - dR)/2, toi da **rtt/2** (khong khac phuc duoc bang 2 chieu).
- CLK-06 Mau 1 chieu `Observe(T, rx)`: `T - rx` (mod 24 h, [-12 h, 12 h)); CAT-062 stamp la luc tinh vi tri nen co the CU (tuoi >= 0, tre >= 0) => `T - rx <= offset that`: **lay MAX** trong cua so `oneWayWindowMs`=120 s (cuc tri dung phia, la can duoi; ban ghi dau tien gia dinh tuoi 0). Toan ban ghi cu -> uoc luong thap hon that toi da bang tuoi nho nhat.
- CLK-07 Co mau 2 chieu hop le -> offset lay tu mau 2 chieu (chat luong TWOWAY, mau 1 chieu chi la can duoi/phat hien nhay gio); khong -> ONEWAY; chua co mau -> NONE (offset 0).
- CLK-08 Nhay gio radar: mau 2 chieu lech uoc luong hien tai > `stepMs`=2 s, hoac mau 1 chieu CAO hon uoc luong > `stepMs` (nhay toi), hoac `backStepCount`=2 mau 1 chieu LIEN TIEP thap hon uoc luong > `backStepMs`=30 s (nhay lui; gio cu hop le chi tre vai giay) -> **dat lai bo uoc luong** (xoa mau, REQ cho), `clockSteps`++, `epoch`++ (= clockSteps), mau kich hoat duoc nap lai lam mau dau cua thoi ky moi; `Reset()` khong dua bo dem ve 0. Nhay lui < 30 s o che do 1 chieu KHONG phat hien duoc (giong goi cu); mau 2 chieu (keep-alive 60 s) se bat.
- CLK-09 Mui gio / nua dem: radar lech nguyen gio (+7 h) la offset binh thuong; nua dem C2 va nua dem radar xu ly bang mod 24 h; truc C2 (`rxTimeMs`, `correctedTimeMs`) la gio tuong tuyet doi nen **don dieu qua nua dem**.
- CLK-10 `CorrectedTime`: `rawRadarTime` (tho), `rawUnwrapMs` (gio radar tho unwrap lien tuc trong epoch: tien theo moc, goi muon <= 12 h giu vi tri lui, KHONG +24 h), `rxTimeMs` (= wallTicks*MS_PER_TICK), `correctedTimeMs` = `rawMs - offset` dat trong +-12 h quanh `rxTimeMs`, `quality`, `epoch`. `rawRadarTime >= TICKS_PER_DAY` -> `valid=false`, khong lam mau. Khi offset doi, thu tu trong cung radar van theo `rawUnwrapMs`; `correctedTime` cua ban ghi chot luc nhan (khong tinh lai).

### 8.3 Lich su quy dao (`TrackHistory`, `TrackTable`)
Khoa quy dao (linkId, TN); thu tu trong 1 quy dao = (`epoch`, `rawUnwrapMs`).
- HST-01..04 Vong `HistoryConfig::depth`=256; chen dung cho; goi muon (khong phai moi nhat) giu lai, `late`++; trung (cung epoch+rawUnwrapMs+noi dung LinkTrack, khong tinh TSB) -> bo, `dup`++; cung gio khac noi dung = ban ghi rieng, den sau la moi nhat; khi day, ban ghi cu hon ban ghi cu nhat bi bo (`dropped`++). Vi tri hien tai = moi nhat.
- HST-05 TSE: song -> chet + **tombstone** (gio TSE lon nhat); TSE cho TN chua thay cung tao tombstone; UPD moi/cu den sau TSE -> `blocked`++ (UPD KHONG BAO GIO hoi sinh); NEW (TSB) co (epoch, raw) **lon hon han** gio TSE -> song lai, lich su lam lai tu dau; NEW cu hon hoac bang -> `blocked`. TSE CU hon ban ghi moi nhat (quy dao da cap nhat sau do) -> `ING_STALE_TSE`, bo qua. Tombstone het han sau `tombstoneSec`=120 (chia timeScale) -> quen.
- HST-06 TSE lap (2 khoi) -> `ING_DUP`, `dup`++, `terminated` chi 1.
- HST-07 Radar nhay gio: epoch moi > epoch cu nen ban ghi gio tho nho hon van la moi nhat (khong dong bang); goi muon cua epoch cu chen o phan cu.
- HST-08 `gap`: ban ghi moi nhat cach ban ghi moi nhat truoc (cung epoch) > `gapFactor`(1.5) * `updatePeriodSec`(5)/timeScale; goi muon lap khoang trong khong tru gap da dem.
- HST-09 Quet quy dao "ma": `Sweep(linkId, nowMono)` xoa quy dao khong nhan goi nao hop le (ke ca late/dup) qua `staleSec`=45/timeScale (KHONG tao tombstone), `staleRemoved`++. C2Client quet moi 1 s/scale.
- HST-10 `TrackTable`: `Ingest/Terminate/Sweep/History/Stats/SetConfig`; `Snapshot()` = vi tri hien tai cua quy dao song (ke ca nap bang `Upsert` cu, khong co lich su, truong gio = 0); TN ngoai 1..4095 -> `ING_REJECTED`; `Stats` cong don theo link, khong mat khi xoa quy dao/`ClearLink`; `Remove`/`ClearLink` xoa ca lich su + tombstone.

### 8.4 Quy trinh C2Client (CLK-11..13)
- CLK-11 Moi lien ket 1 `ClockSync`. Gui REQ_CONNECT (luc mo phien va moi lan keep-alive 60 s/scale): `OnReqSent`; nhan ACK_CONNECT: `OnAck`. Sau ACK_CONNECT dau tien gui them `syncBurst`=3 REQ_CONNECT toi cong phien cach `syncBurstGapSec`=1 s/scale (lam moi hop le, de hoi tu nhanh), sau do chi theo keep-alive. Moi ban ghi CAT-062 (ke ca TSE): RX stamp -> `Observe` -> `TrackRecord` -> `TrackTable::Ingest/Terminate`. `C2Client::Sync()`, `LinkInfo::sync`, `LinkInfo::hist` bao: offset, rtt, quality, clockSteps, rejectedAcks, late, dup, gap, blocked, staleRemoved.
- CLK-12 PurServer gui TSE 2 lan (SRV-11); C2 khu trung (HST-06).
- CLK-13 C2Client quet quy dao "ma" moi 1 s/scale (HST-09); `HistoryConfig::timeScale` do nguoi goi dat cung `ClientConfig::timeScale` (Hub tu dat theo `CenterConfig::timeScale`).

### 8.5 Hop nhat (MRG)
- MRG-01 `MergeAtTime(tracks, T, maxExtrapMs=60 s)` / `C2Hub::Merged(T)`: sap theo `correctedTimeMs` tang (hoa: linkId, TN).
- MRG-02 Ngoai suy ve T neu `hasVel` va |T - corrected| <= maxExtrapMs: phang cuc bo, 111194.9 m/do, dN = v cos(hdg) dt, dE = v sin(hdg) dt, kinh do chuan hoa [-180, 180); khong ngoai suy -> giu nguyen. (Sai so cau/elip ~0.5 % khoang dich chuyen: ngoai pham vi test.)

### 8.6 Mau thuan/diem mo ho can director xac nhan
1. REQ_CONNECT tren cong phien nay duoc ACK (doi SRV-06) - can de keep-alive 60 s lam mau 2 chieu; neu khong, chi con burst + mau 1 chieu sau cua so 600 s.
2. Cac test CLI cu dat `syncBurst=0` de dem REQ chinh xac (CFx, CLI-08); mac dinh san pham la 3.
3. |offset| = 12 h (CLK-02).
4. Nhay lui gio radar < 30 s o che do 1 chieu khong phat hien (CLK-08); 2 ban ghi dau sau nhay lui co the chen nham vao epoch cu (tinh late).
5. Khong dung UDP proxy: hoan vi/tre goi duoc mo phong bang radar gia gui truc tiep (proxy doi cong nguon, bi CLI-04 loai). NET_10..12 dung radar gia; NET_13..15 qua PurServer that.
