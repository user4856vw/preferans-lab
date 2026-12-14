#include "experiment.hpp"
#include <iostream>

int main() {
    for (int mode=0;mode<=5;++mode) {
        for (int declarer=0;declarer<3;++declarer) {
            pref::Position position{};
            position.trump=mode==5?pref::no_trump:mode;
            position.misere=mode==5;
            position.declarer=declarer;
            for (int actor=0;actor<3;++actor)
                for (int a=0;a<=10;++a)
                    for (int b=0;b<=10;++b)
                        std::cout << mode << ' ' << declarer << ' ' << actor << ' ' << a << ' ' << b << ' '
                                  << pref::experiment_signed_tricks(position,actor,b-a) << '\n';
        }
    }
}
