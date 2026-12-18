#ifndef CRESCENDO_PLATFORM_VIBRA_H
#define CRESCENDO_PLATFORM_VIBRA_H

namespace cr {

class Vibra {
public:
    enum Pattern {
        Tap = 0,
        Toggle = 1,
        Confirm = 2,
        LongPress = 3
    };

    static Vibra &instance();
    void pulse(Pattern p);

private:
    Vibra();
    ~Vibra();
    Vibra(const Vibra &);
    Vibra &operator=(const Vibra &);

    void *impl_;
};

} // namespace cr

#endif // CRESCENDO_PLATFORM_VIBRA_H
