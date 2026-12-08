@echo off
rem Abre a versao web da central no Windows com dois cliques:
rem prepara o ambiente do Python na primeira vez, liga o servidor
rem e abre http://localhost:5000 no navegador.
setlocal
cd /d "%~dp0"
title Escuro - Central de Atendimento

rem Procura o Python: primeiro o atalho "py", depois "python".
set "PY="
py -3 --version >nul 2>nul
if not errorlevel 1 set "PY=py -3"
if defined PY goto tem_python
python --version >nul 2>nul
if not errorlevel 1 set "PY=python"
if defined PY goto tem_python
echo Python nao encontrado.
echo Instale o Python 3 de 64 bits em https://www.python.org/downloads/ e abra este arquivo de novo.
goto fim

:tem_python
rem Sem a biblioteca compilada, compila o codigo em C.
if exist libsac.dll goto tem_biblioteca
echo Compilando o codigo em C...
powershell -NoProfile -ExecutionPolicy Bypass -File build.ps1
if errorlevel 1 goto erro

:tem_biblioteca
if exist ".venv\Scripts\python.exe" goto tem_ambiente
echo Preparando o ambiente do Python, so na primeira vez...
%PY% -m venv .venv
if errorlevel 1 goto erro

:tem_ambiente
".venv\Scripts\python.exe" -c "import flask" >nul 2>nul
if not errorlevel 1 goto ligar
echo Instalando o Flask, so na primeira vez. Precisa de internet...
".venv\Scripts\python.exe" -m pip install -r requirements.txt
if errorlevel 1 goto erro

:ligar
echo.
echo Abrindo http://localhost:5000 no navegador.
echo Para desligar o servidor, feche esta janela.
echo.
rem Espera o servidor subir antes de abrir o navegador.
start "" /b cmd /c "ping -n 4 127.0.0.1 >nul & start http://localhost:5000"
".venv\Scripts\python.exe" app.py
goto fim

:erro
echo.
echo Nao deu certo. Veja a mensagem acima.

:fim
pause
