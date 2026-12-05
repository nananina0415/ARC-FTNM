// 라즈베리 파이 네이티브(nnix-on-pi) 빌드의 시작. nnix_posix.c의 __wrap_main 자리다.
// 앱은 게임 폴더를 현재 디렉터리로 삼아 실행되므로 에셋과 설정(XDG_CONFIG_HOME)을 그 폴더에서 연다.
// 파일과 디렉터리는 파이의 musl이 그대로 연다.

#include <SDL.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>

extern int __real_main(int argc, char **argv);

int __wrap_main(int argc, char **argv)
{
    static char name[] = "cdogs";
    static char *defaults[] = { name, NULL };
    static char app_directory[PATH_MAX];
    if (getcwd(app_directory, sizeof app_directory))
        setenv("XDG_CONFIG_HOME", app_directory, 1);
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    return argc > 0 ? __real_main(argc, argv) : __real_main(1, defaults);
}
