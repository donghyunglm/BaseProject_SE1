# UI 글꼴

Pretendard Regular·Bold를 게임 프로세스에서만 등록해 사용한다. 별도의 OS 글꼴 설치가 필요하지 않다. 파일이 없거나 한글 글리프 생성에 실패하면 초기화 오류를 보고한다.

- 원본: https://github.com/orioncactus/pretendard
- 배포 경로: `packages/pretendard/dist/public/static/Pretendard-Regular.otf`, `Pretendard-Bold.otf`
- 저작권 및 SIL Open Font License: `OFL-Pretendard.txt`
- 용도: 제목 22~25px Bold, 본문 17~18px Regular, 지도 보조 정보 13~15px.

기존 `wglUseFontBitmapsW`의 1비트 글리프를 사용하지 않는다. GDI의 8비트 계조 커버리지를 GPU 글리프 아틀라스에 캐시하고, 한 문자열의 글자를 한 번의 계측된 Draw Call로 그린다. 한글 폭 측정과 줄바꿈도 같은 글리프의 전진 폭을 사용한다.
