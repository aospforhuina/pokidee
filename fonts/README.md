# 폰트

셸이 쓰는 Pretendard. `shell/Theme.qml`의 `fontFamily`가 `"Pretendard"`이고,
9개 웨이트가 한 패밀리라 Qt가 무게에 맞는 파일을 스스로 고른다
(`font.bold: true` → Bold).

## 저장소에 둔 것

셸이 실제로 쓰는 두 웨이트만 커밋한다 — 나머지 7개는 14MB 중 11MB를 차지해
저장소를 쓸데없이 키운다. 필요해지면 그때 추가한다.

```
Pretendard-Regular.otf
Pretendard-Bold.otf
```

전체 9개 웨이트(Thin·ExtraLight·Light·Medium·SemiBold·ExtraBold·Black 포함)는
<https://github.com/orioncactus/pretendard>의 릴리스에서 받는다.

## 설치

폰트는 저장소에 있다고 쓸 수 없다 — 시스템 폰트 디렉터리에 넣고 캐시를 갱신해야
한다. 기계마다 한 번:

```sh
mkdir -p ~/.local/share/fonts
cp ~/perennis/fonts/*.otf ~/.local/share/fonts/
fc-cache -f
fc-list | grep -i pretendard   # 확인
```

## 왜 지정하는가

지정하지 않으면 Qt가 DejaVu Sans를 고른다 (VM 실측 기본 sans-serif). macOS 룩에서
폰트가 가장 큰 격차라서 `Theme.qml`에 패밀리를 못박았다.

## 라이선스

Pretendard는 **SIL Open Font License 1.1**이다. 저작자는 Kil Hyung-jin이며,
본고딕(Source Han Sans)과 Inter를 바탕으로 한다. 라이선스 전문은 위 저장소에 있다.
