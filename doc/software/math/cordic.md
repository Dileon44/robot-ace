# CORDIC в проекте

## Назначение

CORDIC используется как аппаратный backend тригонометрии для быстрых вычислений
FOC: `sin/cos` и `atan2 + modulus`. Приложение не знает о периферии CORDIC.

## Уровни API

### 1. MCU-драйвер

`mcu/stm32g4/common/cordic.h` — низкоуровневый C-интерфейс в Q1.31:

- `Mcu_Cordic_Init()`;
- `Mcu_Cordic_SetPrecisionCycles(cycles)`;
- `Mcu_Cordic_SinCosQ31(angle/pi, modulus, &sin, &cos)`;
- `Mcu_Cordic_Atan2ModulusQ31(x, y, &angle/pi, &modulus)`.

### 2. Backend платы

`boards/b_g431b_esc1/cordic_math.hpp` — `boards::b_g431b_esc1::CordicMath`.
Он переводит физические радианы и произвольные `x/y` в Q1.31, вызывает CORDIC
и возвращает float-структуры.

### 3. Контракт приложения

`app/math/trig.hpp`:

```cpp
namespace app::math {
struct SinCos { float sine; float cosine; };
struct Polar { float angle_rad; float magnitude; };

class FloatMath { /* программный/reference backend */ };

template <class M>
concept TrigBackend = requires(float radians, float y, float x) {
    { M::SinCos(radians) } -> std::same_as<SinCos>;
    { M::Atan2Modulus(y, x) } -> std::same_as<Polar>;
    { M::Atan2(y, x) } -> std::same_as<float>;
};
}
```

Будущее моторное ядро параметризуется backend-ом на этапе компиляции:

```cpp
template <app::math::TrigBackend Math>
class MotorCore {
    // ...
    auto sc = Math::SinCos(electrical_angle);
};

// composition root платы:
using BoardMath = boards::b_g431b_esc1::CordicMath;
MotorCore<BoardMath> motor;
```

Это даёт:

- приложение не включает `cordic.h`/`cordic_math.hpp`;
- нет виртуальных вызовов на пути FOC;
- `FloatMath` используется на хосте и как эталон для тестов;
- плата выбирает backend в composition root.

Инициализация выполняется один раз в строке запуска платы:
`CordicMath::Init()` после `Mcu_Init()`.

## Принятые настройки

- точность по умолчанию: 6 циклов (24 итерации);
- вход `sin/cos`: угол, делённый на π, Q1.31;
- вход `atan2/modulus`: `x,y` нормируются в диапазон ≤ 0.5 по максимуму,
  чтобы не насыщать Q1.31; результат модуля масштабируется обратно;
- результат `sin/cos` читается как RES1=sin, RES2=cos.

## Результаты измерений на B-G431B-ESC1

Условия: STM32G431, SYSCLK/HCLK 170/85 МГц, TIM1 clock 85 МГц,
сборка `dev -Og`, вывод через отладочный USART.

Проверялось:

- `SinCos`: 4096 углов на диапазоне `[-2π, 2π]` против `FloatMath`;
- `Atan2Modulus`: 1024 угла × 5 радиусов (`0.01 ... 100`) против `FloatMath`;
- такты: DWT CYCCNT, 2000 итераций, прерывания на время замера выключены.

| CORDIC cycles | max sin error | max cos error | max atan error, rad | max modulus rel. error | Cordic SinCos, cycles | Float SinCos, cycles | Cordic Atan2+Mod, cycles | Float Atan2+Mod, cycles |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 4 | 3.05e-5 | 3.07e-5 | 3.12e-5 | 1.68e-6 | 188 | 334 | 246 | 256 |
| 6 | 1.61e-6 | 1.67e-6 | 2.26e-6 | 2.62e-6 | 190 | 334 | 248 | 256 |

Сырые строки лога:

```text
CORDIC p=4 sin=0.00003054 cos=0.00003072 ang=0.00003123 mag=0.00000168 cyc_sc=188 cyc_fsc=334 cyc_atan=246 cyc_fatan=256
CORDIC p=6 sin=0.00000161 cos=0.00000167 ang=0.00000226 mag=0.00000262 cyc_sc=190 cyc_fsc=334 cyc_atan=248 cyc_fatan=256
```

Вывод:

- 6 циклов даёт ошибку порядка `2e-6`, этого достаточно для FOC float-вычислений;
- `SinCos` через CORDIC экономит около 144 тактов на вызов (~43%) относительно float-варианта;
- `Atan2Modulus` через CORDIC почти не даёт выигрыша: обёртка тратит такты на
  нормализацию и деление, а программный `atan2 + sqrt` на M4F уже эффективен;
- CORDIC разумно использовать прежде всего для `SinCos` в контуре Парка/обратного
  Парка; `atan2` оставить на float, пока профилирование не потребует иного.
