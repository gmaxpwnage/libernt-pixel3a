@echo off
rem Starts the Phone Service with the pretended radio and the app, then a text and a call arrive
sc start PhoneSvc
ping -n 4 127.0.0.1 > nul
start phone.exe
ping -n 10 127.0.0.1 > nul
echo +15550107788 Are you coming to dinner tonight?> X:\phonetest\sms
ping -n 15 127.0.0.1 > nul
echo +15550107788> X:\phonetest\ring
cmd /k
