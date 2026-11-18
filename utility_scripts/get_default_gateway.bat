@echo off
for /f "tokens=3" %%l in ('netstat -rn ^| findstr /r /c:"^ *0\.0\.0\.0\>"') do @echo %%l