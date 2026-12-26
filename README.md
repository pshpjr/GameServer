# MMORPG 프로젝트

## 빌드

빌드 전에 저장소 루트에서 `git submodule update --init --recursive`를 실행해 서브모듈도 로딩해야 합니다.

CMake 3.28 이상, Ninja, vcpkg, Git, Python 3.9 이상 필요.
`VCPKG_ROOT` 설정 필요

```powershell
git submodule update --init --recursive
$env:VCPKG_ROOT = 'C:/vcpkg' # 실제 설치 경로로 변경
```

## 포트폴리오
- [포트폴리오 보기(HTML)](https://pshpjr.github.io/GameServer/)
- [PDF 다운로드](https://pshpjr.github.io/GameServer/portfolio.pdf)

공개본은 `portfolio/index.html`과 `portfolio/portfolio.pdf`에 있습니다.

## 구현 영상
[컨텐츠 설명 영상][content_youtube]

<!--
## 설명 PPT 
[프로젝트 설명 ppt][ppt_link]
-->
### 연관 repo
- [더미](https://github.com/pshpjr/Dummy)
- [언리얼 클라](https://github.com/pshpjr/portfolioGameClient)
- [모니터링 서버](https://github.com/pshpjr/portfolio_monitorServer)

[content_youtube]: https://youtu.be/1dfFf-s-4o0

[ppt_link]: https://www.canva.com/design/DAGbd6GcDWc/GUmWUAsqyBNxz8Gwb7F4dw/view?utm_content=DAGbd6GcDWc&utm_campaign=designshare&utm_medium=link2&utm_source=uniquelinks&utlId=he43e243e83
