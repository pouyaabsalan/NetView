@echo off
cd /d "%~dp0"
windres resources.rc -O coff -o resources.o || exit /b 1
g++ -std=c++20 -O2 -s -Wall -Wextra -municode -mwindows main.cpp app_window.cpp net_monitor.cpp ping_monitor.cpp ui_renderer.cpp startup_mgr.cpp firewall_mgr.cpp updater.cpp resources.o -o ..\NetView.exe -static-libgcc -static-libstdc++ -Wl,-Bstatic -lstdc++ -lpthread -Wl,-Bdynamic -ld2d1 -ldwrite -ldwmapi -liphlpapi -ltdh -lwinhttp -ladvapi32 -lshell32 -lcomdlg32 -lversion -lole32 -loleaut32 -luuid -lws2_32 -luser32 -lgdi32 || exit /b 1
python -c "import ctypes,struct; nt=ctypes.WinDLL('ntdll'); d=open(r'..\NetView.exe','rb').read(); ws,fs=ctypes.c_ulong(),ctypes.c_ulong(); nt.RtlGetCompressionWorkSpaceSize(0x0102,ctypes.byref(ws),ctypes.byref(fs)); w=ctypes.create_string_buffer(ws.value); o=ctypes.create_string_buffer(len(d)+4096); f=ctypes.c_ulong(); assert nt.RtlCompressBuffer(0x0102,d,len(d),o,len(o),4096,ctypes.byref(f),w)==0; open(r'installer\payload.bin','wb').write(b'NVPK'+struct.pack('<I',len(d))+o.raw[:f.value])" || exit /b 1
cd installer
windres setup.rc -O coff -o setup.o || exit /b 1
g++ -std=c++20 -O2 -s -Wall -Wextra -municode -mwindows setup.cpp setup.o -o ..\..\NetView-Setup.exe -static-libgcc -static-libstdc++ -Wl,-Bstatic -lstdc++ -lpthread -Wl,-Bdynamic -ld2d1 -ldwrite -ldwmapi -lshell32 -lole32 -luuid -ladvapi32 -luser32 -lgdi32 || exit /b 1
echo NetView V 0.0.6 build completed successfully.
