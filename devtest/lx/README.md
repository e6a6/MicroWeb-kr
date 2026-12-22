# HP 200LX 회귀시험 (MAME)

실기 ROM이 도는 MAME HP 200LX에서 MicroWeb을 모드 b로 돌리고, 화면을 `expected/`의 그림과 비교한다.
다른 화면 모드는 DOSBox-X(`devtest/run.ps1`)로 간단히 확인한다.

```
python -X utf8 devtest/lx/run.py                  전체(약 10초). 마지막 줄이 ALL OK 또는 FAILED
python -X utf8 devtest/lx/run.py ime menu         고른 시험만
python -X utf8 devtest/lx/run.py --exe OLD.EXE    다른 빌드로
python -X utf8 devtest/lx/run.py --update ime     새 화면을 기준으로 받아들임
```

- 화면이 다르면 `devtest/out/lx/run/시험/diff-이름.png`에 나온 화면, 기준, 차이를 위에서부터 차례로 남긴다.
  의도한 변경인지 눈으로 보고 나서 `--update`를 쓴다.
- `m` 키의 메모리 보고에서 오류 번호와 남은 스택도 확인한다.
- 시험할 파일은 `project/DOS/MicroWeb.exe`(`devtest/build.sh`의 결과)와 저장소의 DAT, FNT다.
- 시험은 `run.py`의 `TESTS`에 더한다. 쓸 수 있는 단계는 `lxmame.py`의 `key`, `keys`, `typed`, `loaded`, `settle`, `snap`, `status`다.

## 준비

- 이 저장소 옆의 `mame-hp200lx`(또는 환경 변수 `HP200LX_MAME`)와 Python의 Pillow가 있어야 한다. 그 폴더는 읽기만 한다.
- 기준 기계 상태는 처음에 `devtest/out/lx/golden`에 만들고, MAME가 바뀌면 다시 만든다.
- **HP ROM과 `devtest/out/lx`의 기계 상태는 저장소에 올리지 않는다.** `expected/`에는 MicroWeb이 그린 화면만 둔다.

## 실기와 다른 점

- CPU는 순정 속도(7.92MHz)이고, 속도는 실기와 정확히 같지 않다. 빠르기는 실기에서 본다.
- 메모리 카드와 네트워크가 없다. 접속과 POST는 시험하지 못한다.
- 화면은 켜짐과 꺼짐뿐이라 LCD의 농담과 잔상은 볼 수 없다.
