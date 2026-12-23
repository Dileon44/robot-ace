# CORDIC в проекте

## Назначение

CORDIC используется как аппаратный backend тригонометрии для быстрых вычислений
FOC: `sin/cos` и `atan2 + modulus`. Приложение не знает о периферии CORDIC.

## Нормированный угол

Канонический угол для быстрых вычислений — `app::domain::NormalizedAngle`:
signed Q1.31 значение `angle/pi` в диапазоне `[-1, 1)`, то есть `[-pi, pi)`.

Полный оборот `2*pi` заворачивается по модулю `2^32`, поэтому:

- сложение с калибровочным смещением — обычное сложение;
- умножение на число пар полюсов — умножение с переполнением;
- вход CORDIC получается без преобразований:

```cpp
s32 angle_q31 = electricalAngle.q31;
```

AS5600 имеет 12-битный угол; он размещается в старших разрядах Q1.31:

```cpp
u16 raw = sensor->GetRawAngle();
NormalizedAngle angle = NormalizedAngle::FromQ31(
    static_cast<s32>(static_cast<u32>(raw) << 20U));
```

Радианы и градусы остаются удобными представлениями:

```cpp
float rad = angle.Radians();
float deg = angle.Degrees();
```

## Уровни API

### 1. MCU-драйвер

`mcu/stm32g4/common/cordic.h` — C-интерфейс в Q1.31:

- `Mcu_Cordic_Init()`;
- `Mcu_Cordic_SetPrecisionCycles(cycles)`;
- `Mcu_Cordic_SinCosQ31(angle/pi, modulus, &sin, &cos)`;
- `Mcu_Cordic_Atan2ModulusQ31(x, y, &angle/pi, &modulus)`.

Драйвер **переписывает `CORDIC_CSR` перед каждым вызовом**. Это оставлено
намеренно: приложению и будущим функциям удобно переключать `sin/cos`,
`atan2/modulus` и точность без отдельного состояния инициализации CSR.

### 2. Backend платы

`boards/b_g431b_esc1/cordic_math.hpp` — `CordicMath`:

```cpp
CordicMath::SinCos(NormalizedAngle angle); // прямой Q31-путь
CordicMath::SinCos(float radians);         // удобный float-путь
CordicMath::Atan2Modulus(y, x);
CordicMath::Atan2(y, x);
```

Для `SinCos(NormalizedAngle)` нет `remainder`, деления на π и float → Q31:
угол сразу передаётся в CORDIC.

### 3. Контракт приложения

`app/math/trig.hpp`:

```cpp
namespace app::math {
struct SinCos { float sine; float cosine; };
struct Polar { float angle_rad; float magnitude; };
class FloatMath { /* reference backend */ };

template <class M>
concept TrigBackend = /* SinCos(NormalizedAngle), SinCos(float),
                         Atan2Modulus, Atan2 */;
}
```

Будущее моторное ядро параметризуется backend-ом на этапе компиляции:

```cpp
template <app::math::TrigBackend Math>
class MotorCore {
    auto sc = Math::SinCos(electricalAngle);
};
```

В composition root платы выбирается `boards::b_g431b_esc1::CordicMath`.
`CordicMath::Init()` вызывается один раз после `Mcu_Init()`.

## Результаты измерений после перехода на Q1.31-угол

Условия: STM32G431, 170 МГц, сборка `dev -Og`, DWT CYCCNT, 2000 итераций,
точность CORDIC 6 циклов.

Проверка точности: 4096 значений Q1.31 на полном диапазоне против `FloatMath`.

| Показатель | Значение |
|---|---:|
| max ошибка sin | 1.61e-6 |
| max ошибка cos | 1.55e-6 |
| CORDIC raw Q1.31 с переписыванием CSR | 78 тактов |
| CORDIC raw Q1.31 без переписывания CSR (CSR настроен один раз) | 29 тактов |
| Вклад переписывания CSR | 49 тактов, 62% от raw-вызова с CSR |
| `CordicMath::SinCos(NormalizedAngle)` полностью | 128 тактов |
| `FloatMath::SinCos(NormalizedAngle)` | 187 тактов |

Сырая строка лога:

```text
NORMQ sin=0.00000161 cos=0.00000155 cfg=78 nocfg=29 api=128 flt=187 cfg_pct=62
```

Вывод:

- переписывание CSR заметно на фоне самого CORDIC (29 → 78 тактов), но полный
  вызов `CordicMath::SinCos(NormalizedAngle)` всё равно быстрее float-варианта
  (128 против 187 тактов) и оставляет гибкость переключения функций CORDIC;
- если в будущем профилирование покажет нехватку тактов, можно добавить
  zero-overhead режим с настройкой CSR один раз, не меняя API приложения;
- 29 тактов без CSR — ориентир для оптимизированного горячего пути.

## Более ранние измерения (до нормализации угла)

До перехода на `NormalizedAngle` универсальная обёртка с нормализацией float
и переписыванием CSR давала около 190 тактов на `SinCos` при 6 циклах точности
против 334 тактов у float-варианта. Переход на Q1.31 убрал из горячего пути
`remainder`, деление и преобразование float → Q31.
