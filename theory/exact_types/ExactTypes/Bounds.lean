/-!
# exact_types, the bounds of a value with no exact fraction

`includes/base/exact_types/bounds/exact_bounds.c` holds a value between two integers at one power of two. The proofs
here are on the numbers. `Divide` proves that the division of the C gives the quotient and the rest that they use.

- `step`, `rootLoop`. The loop of `bounds_integer_root`: Newton's step from a guess, while the step goes down.
- `cross_le`, `le_step`, `square_le_of_stop`. No step goes below a number whose square is at or below the value.
  The square of the guess where the loop stops is at or below the value too.
- `rootLoop_spec`, `root_unique`. From a guess that no such number passes, the loop gives one integer. Its square is at
  or below the value, and the square of the next integer is above it. A count of steps equal to the guess bounds the
  loop, which the C does not need: each step but the last goes down.
- `start_above`, `integer_root`. The first guess, 2 to half the bits of the value rounded up, is high enough for that.
- `floor_above`, `floor_below`. The floor that `bounds_floor` gives, for a fraction of each sign.
- `floor_square`, `root_lower`, `root_upper`, `root_exact`. The two sides of `exact_bounds_root`, as squares of the
  bounds against the fraction. The bounds are equal only where the fraction times `4 ^ bits` is their square.
- `Values`, `below_sound`, `above_sound`, `equal_sound`. An order that `exact_bounds_order` gives is the order of the
  two values, for all values that the integers go into with their order.
- `Numbers`, `integers`. Such values with a sum, an opposite and a product, and the integers as one case of them.
- `sum_low`, `sum_high`, `difference_low`, `difference_high`. The two sides of `exact_bounds_sum` and
  `exact_bounds_difference`.
- `product_low`, `product_high`. The least and the greatest of the four products hold the product, for each sign.
- `more_low`, `more_high`, `fewer_low`, `fewer_high`. The two sides of `exact_bounds_at`.
- `Powers`, `power`, `Digits`. The loop of `bounds_log2_digits` as steps from a value at least 1 and below 2.
- `digits_rest`, `digits_power`, `digits_bounds`. The digits are the largest integer whose power of two is not above the
  value to the power `2 ^ n`. That is the lower bound of `exact_bounds_log2`, and the next integer is the upper.
- `digits_start`. The digits of the C start at the whole power of two in the fraction.
-/

namespace ExactTypes.Bounds

/-! ## The integer root -/

/-- Newton's step for the root of `value` from `guess`. -/
def step (value guess : Nat) : Nat := (guess + value / guess) / 2

/-- The loop of `bounds_integer_root`. It keeps a step that goes down, and stops at the first that does not. -/
def rootLoop (value : Nat) : Nat → Nat → Nat
  | 0, guess => guess
  | fuel + 1, guess => if step value guess < guess then rootLoop value fuel (step value guess) else guess

/-- The product of two numbers that sum to `2 * r` is at most the square of `r`. -/
theorem cross_le (r g : Nat) : (2 * r - g) * g ≤ r * r := by
  rcases Nat.le_total g r with h | h
  · obtain ⟨d, rfl⟩ := Nat.exists_eq_add_of_le h
    have e : 2 * (g + d) - g = g + 2 * d := by omega
    rw [e]
    have left : (g + 2 * d) * g = g * g + 2 * (d * g) := by
      rw [Nat.add_mul, Nat.mul_assoc]
    have right : (g + d) * (g + d) = g * g + 2 * (d * g) + d * d := by
      rw [Nat.add_mul, Nat.mul_add, Nat.mul_add, Nat.mul_comm g d]
      omega
    omega
  · obtain ⟨d, rfl⟩ := Nat.exists_eq_add_of_le h
    rcases Nat.le_total r d with k | k
    · have e : 2 * r - (r + d) = 0 := by omega
      rw [e, Nat.zero_mul]
      exact Nat.zero_le _
    · obtain ⟨c, rfl⟩ := Nat.exists_eq_add_of_le k
      have e : 2 * (d + c) - (d + c + d) = c := by omega
      rw [e]
      have left : c * (d + c + d) = 2 * (c * d) + c * c := by
        rw [Nat.mul_add, Nat.mul_add]
        omega
      have right : (d + c) * (d + c) = d * d + 2 * (c * d) + c * c := by
        rw [Nat.add_mul, Nat.mul_add, Nat.mul_add, Nat.mul_comm d c]
        omega
      omega

/-- A step does not go below a number whose square is at or below the value. -/
theorem le_step {value guess r : Nat} (positive : 0 < guess) (h : r * r ≤ value) : r ≤ step value guess := by
  have quotient : 2 * r - guess ≤ value / guess :=
    (Nat.le_div_iff_mul_le positive).mpr (Nat.le_trans (cross_le r guess) h)
  unfold step
  omega

/-- Where the step does not go down, the square of the guess is at or below the value. -/
theorem square_le_of_stop {value guess : Nat} (positive : 0 < guess) (h : ¬ step value guess < guess) :
    guess * guess ≤ value := by
  unfold step at h
  exact (Nat.le_div_iff_mul_le positive).mp (by omega)

/-- The loop gives the integer root, from a guess at or above each number whose square is at or below the value. -/
theorem rootLoop_spec (value : Nat) (some_value : 0 < value) :
    ∀ (fuel guess : Nat), guess ≤ fuel → 0 < guess → (∀ r, r * r ≤ value → r ≤ guess) →
      rootLoop value fuel guess * rootLoop value fuel guess ≤ value ∧
        value < (rootLoop value fuel guess + 1) * (rootLoop value fuel guess + 1) := by
  intro fuel
  induction fuel with
  | zero =>
    intro guess bound positive _
    omega
  | succ fuel ih =>
    intro guess bound positive above
    unfold rootLoop
    by_cases h : step value guess < guess
    · rw [ite_eq_left h]
      have one : 1 ≤ step value guess := le_step positive (by omega)
      exact ih (step value guess) (by omega) (by omega) (fun r hr => le_step positive hr)
    · rw [ite_eq_right h]
      refine ⟨square_le_of_stop positive h, ?_⟩
      rcases Nat.lt_or_ge value ((guess + 1) * (guess + 1)) with k | k
      · exact k
      · have := above (guess + 1) k
        omega

/-- The first guess of the C is above each number whose square is at or below the value: 2 to half its bits, up. -/
theorem start_above {value bits r : Nat} (fits : value < 2 ^ bits) (h : r * r ≤ value) :
    r ≤ 2 ^ ((bits + 1) / 2) := by
  rcases Nat.lt_or_ge (2 ^ ((bits + 1) / 2)) r with k | k
  · have squares := Nat.mul_le_mul (Nat.le_of_lt k) (Nat.le_of_lt k)
    rw [← Nat.pow_add] at squares
    have wide : 2 ^ bits ≤ 2 ^ ((bits + 1) / 2 + (bits + 1) / 2) :=
      Nat.pow_le_pow_right (by omega) (by omega)
    omega
  · exact k

/-- `bounds_integer_root` on a value of `bits` bits: the integer root. -/
theorem integer_root {value bits : Nat} (some_value : 0 < value) (fits : value < 2 ^ bits) :
    let guess := 2 ^ ((bits + 1) / 2)
    rootLoop value guess guess * rootLoop value guess guess ≤ value ∧
      value < (rootLoop value guess guess + 1) * (rootLoop value guess guess + 1) :=
  rootLoop_spec value some_value _ _ (Nat.le_refl _) (Nat.pow_pos (by omega)) (fun _ h => start_above fits h)

/-- One integer alone has its square at or below the value and the square of the next above it. -/
theorem root_unique {value a b : Nat} (a_low : a * a ≤ value) (a_high : value < (a + 1) * (a + 1))
    (b_low : b * b ≤ value) (b_high : value < (b + 1) * (b + 1)) : a = b := by
  rcases Nat.lt_trichotomy a b with h | h | h
  · have := Nat.mul_le_mul (Nat.succ_le_of_lt h) (Nat.succ_le_of_lt h)
    simp only [Nat.succ_eq_add_one] at this
    omega
  · exact h
  · have := Nat.mul_le_mul (Nat.succ_le_of_lt h) (Nat.succ_le_of_lt h)
    simp only [Nat.succ_eq_add_one] at this
    omega

/-! ## The floor of a fraction -/

/-- A fraction at or above 0: the quotient is its floor. -/
theorem floor_above {top whole : Nat} (positive : 0 < whole) :
    top / whole * whole ≤ top ∧ top < (top / whole + 1) * whole := by
  refine ⟨Nat.div_mul_le_self _ _, ?_⟩
  exact (Nat.div_lt_iff_lt_mul positive).mp (Nat.lt_succ_self _)

/-- A fraction below 0 with a rest: the quotient toward 0 is 1 above the floor, and `bounds_floor` takes the 1 off. -/
theorem floor_below {top whole : Nat} (positive : 0 < whole) (rest : top % whole ≠ 0) :
    (-((top / whole : Nat) : Int) - 1) * whole ≤ -(top : Int) ∧
      -(top : Int) < (-((top / whole : Nat) : Int) - 1 + 1) * whole := by
  have whole_top := Nat.div_add_mod top whole
  have small := Nat.mod_lt top positive
  have cast : (whole : Int) * ((top / whole : Nat) : Int) + ((top % whole : Nat) : Int) = top := by
    exact_mod_cast whole_top
  have low : (-((top / whole : Nat) : Int) - 1) * whole = -((whole : Int) * ((top / whole : Nat) : Int)) - whole := by
    rw [Int.sub_mul, Int.neg_mul, Int.one_mul, Int.mul_comm]
  have high : (-((top / whole : Nat) : Int) - 1 + 1) * whole = -((whole : Int) * ((top / whole : Nat) : Int)) := by
    rw [Int.sub_add_cancel, Int.neg_mul, Int.mul_comm]
  rw [low, high]
  omega

/-! ## The bounds of a root -/

/-- A square is at or below a fraction where it is at or below the floor of the fraction. -/
theorem floor_square {top whole r : Nat} (positive : 0 < whole) :
    r * r ≤ top / whole ↔ r * r * whole ≤ top :=
  Nat.le_div_iff_mul_le positive

/-- The lower bound: `lower ^ 2 * whole` is at or below `part * 4 ^ bits`. Thus `lower` is at or below the root of
`part / whole` times `2 ^ bits`. -/
theorem root_lower {part whole bits lower : Nat} (positive : 0 < whole)
    (h : lower * lower ≤ part * 4 ^ bits / whole) : lower * lower * whole ≤ part * 4 ^ bits :=
  (floor_square positive).mp h

/-- The upper bound: `(lower + 1) ^ 2 * whole` is above `part * 4 ^ bits`. -/
theorem root_upper {part whole bits lower : Nat} (positive : 0 < whole)
    (h : part * 4 ^ bits / whole < (lower + 1) * (lower + 1)) :
    part * 4 ^ bits < (lower + 1) * (lower + 1) * whole :=
  (Nat.div_lt_iff_lt_mul positive).mp h

/-- The bounds are equal where the division has no rest and the quotient is the square of the lower bound. That is
where the fraction times `4 ^ bits` is that square, and only there. -/
theorem root_exact {part whole bits lower : Nat} (positive : 0 < whole) :
    (part * 4 ^ bits % whole = 0 ∧ part * 4 ^ bits / whole = lower * lower) ↔
      part * 4 ^ bits = lower * lower * whole := by
  constructor
  · rintro ⟨rest, quotient⟩
    have := Nat.div_add_mod (part * 4 ^ bits) whole
    rw [rest, quotient, Nat.add_zero, Nat.mul_comm] at this
    exact this.symm
  · intro h
    rw [h]
    exact ⟨Nat.mul_mod_left _ _, Nat.mul_div_cancel _ positive⟩

/-! ## The order of two bounded values -/

/-- Values that the integers go into with their order. The real numbers times a power of two are such values. -/
structure Values (α : Type) where
  le : α → α → Prop
  trans : ∀ {a b c : α}, le a b → le b c → le a c
  antisymm : ∀ {a b : α}, le a b → le b a → a = b
  of : Int → α
  strict : ∀ {a b : Int}, le (of a) (of b) → a ≤ b

variable {α : Type} (values : Values α)

/-- `EXACT_BOUNDS_BELOW`: where the upper of `x` is below the lower of `y`, `y` is not at or below `x`. -/
theorem below_sound {x y : α} {upper lower : Int} (x_high : values.le x (values.of upper))
    (y_low : values.le (values.of lower) y) (h : upper < lower) : ¬ values.le y x := by
  intro back
  have := values.strict (values.trans y_low (values.trans back x_high))
  omega

/-- `EXACT_BOUNDS_ABOVE`: where the lower of `x` is above the upper of `y`, `x` is not at or below `y`. -/
theorem above_sound {x y : α} {lower upper : Int} (x_low : values.le (values.of lower) x)
    (y_high : values.le y (values.of upper)) (h : upper < lower) : ¬ values.le x y :=
  below_sound values y_high x_low h

/-- `EXACT_BOUNDS_EQUAL`: where each value has equal bounds and the two are not apart, the values are equal. -/
theorem equal_sound {x y : α} {a b : Int} (x_low : values.le (values.of a) x) (x_high : values.le x (values.of a))
    (y_low : values.le (values.of b) y) (y_high : values.le y (values.of b)) (not_below : ¬ a < b)
    (not_above : ¬ b < a) : x = y := by
  have same : a = b := by omega
  subst same
  exact values.antisymm (values.trans x_high y_low) (values.trans y_high x_low)

/-! ## The sum, the difference and the product -/

/-- `Values` with the sum, the opposite and the product. The real numbers are such values. -/
structure Numbers (α : Type) extends Values α where
  total : ∀ a b : α, le a b ∨ le b a
  mono : ∀ {a b : Int}, a ≤ b → le (of a) (of b)
  add : α → α → α
  neg : α → α
  mul : α → α → α
  of_add : ∀ a b : Int, of (a + b) = add (of a) (of b)
  of_neg : ∀ a : Int, of (-a) = neg (of a)
  of_mul : ∀ a b : Int, of (a * b) = mul (of a) (of b)
  mul_comm : ∀ a b : α, mul a b = mul b a
  add_le : ∀ {a b c d : α}, le a b → le c d → le (add a c) (add b d)
  neg_le : ∀ {a b : α}, le a b → le (neg b) (neg a)
  mul_le : ∀ {a b c : α}, le (of 0) c → le a b → le (mul c a) (mul c b)
  mul_ge : ∀ {a b c : α}, le c (of 0) → le a b → le (mul c b) (mul c a)
  cancel : ∀ {p : Int} {a b : α}, 0 < p → le (mul (of p) a) (mul (of p) b) → le a b

/-- The integers are such values, and thus no two rules of `Numbers` are against each other. -/
def integers : Numbers Int where
  le := (· ≤ ·)
  trans := Int.le_trans
  antisymm := Int.le_antisymm
  of := id
  strict := id
  total := Int.le_total
  mono := id
  add := (· + ·)
  neg := (- ·)
  mul := (· * ·)
  of_add _ _ := rfl
  of_neg _ := rfl
  of_mul _ _ := rfl
  mul_comm := Int.mul_comm
  add_le := Int.add_le_add
  neg_le := Int.neg_le_neg
  mul_le positive h := Int.mul_le_mul_of_nonneg_left h positive
  mul_ge negative h := Int.mul_le_mul_of_nonpos_left negative h
  cancel positive h := Int.le_of_mul_le_mul_left h positive

variable {β : Type} (numbers : Numbers β)

/-- `exact_bounds_sum`, one side: the lower bounds added are at or below the sum. The upper side is the same rule. -/
theorem sum_low {x y : β} {a c : Int} (hx : numbers.le (numbers.of a) x) (hy : numbers.le (numbers.of c) y) :
    numbers.le (numbers.of (a + c)) (numbers.add x y) := by
  rw [numbers.of_add]
  exact numbers.add_le hx hy

theorem sum_high {x y : β} {b d : Int} (hx : numbers.le x (numbers.of b)) (hy : numbers.le y (numbers.of d)) :
    numbers.le (numbers.add x y) (numbers.of (b + d)) := by
  rw [numbers.of_add]
  exact numbers.add_le hx hy

/-- `exact_bounds_difference`: the lower bound takes off the upper bound of `y`, and the upper takes off its lower. -/
theorem difference_low {x y : β} {a d : Int} (hx : numbers.le (numbers.of a) x) (hy : numbers.le y (numbers.of d)) :
    numbers.le (numbers.of (a - d)) (numbers.add x (numbers.neg y)) := by
  rw [Int.sub_eq_add_neg, numbers.of_add, numbers.of_neg]
  exact numbers.add_le hx (numbers.neg_le hy)

theorem difference_high {x y : β} {b c : Int} (hx : numbers.le x (numbers.of b)) (hy : numbers.le (numbers.of c) y) :
    numbers.le (numbers.add x (numbers.neg y)) (numbers.of (b - c)) := by
  rw [Int.sub_eq_add_neg, numbers.of_add, numbers.of_neg]
  exact numbers.add_le hx (numbers.neg_le hy)

/-- An integer times a value between `c` and `d` is at or above each integer at or below both products. -/
theorem side_low {y : β} {a c d m : Int} (hc : numbers.le (numbers.of c) y) (hd : numbers.le y (numbers.of d))
    (low : m ≤ a * c) (high : m ≤ a * d) : numbers.le (numbers.of m) (numbers.mul (numbers.of a) y) := by
  rcases numbers.total (numbers.of 0) (numbers.of a) with h | h
  · refine numbers.trans (numbers.mono low) ?_
    rw [numbers.of_mul]
    exact numbers.mul_le h hc
  · refine numbers.trans (numbers.mono high) ?_
    rw [numbers.of_mul]
    exact numbers.mul_ge h hd

/-- An integer times a value between `c` and `d` is at or below each integer at or above both products. -/
theorem side_high {y : β} {a c d m : Int} (hc : numbers.le (numbers.of c) y) (hd : numbers.le y (numbers.of d))
    (low : a * c ≤ m) (high : a * d ≤ m) : numbers.le (numbers.mul (numbers.of a) y) (numbers.of m) := by
  rcases numbers.total (numbers.of 0) (numbers.of a) with h | h
  · refine numbers.trans ?_ (numbers.mono high)
    rw [numbers.of_mul]
    exact numbers.mul_le h hd
  · refine numbers.trans ?_ (numbers.mono low)
    rw [numbers.of_mul]
    exact numbers.mul_ge h hc

/-- `exact_bounds_product`: the least of the four products is at or below the product of the two values. -/
theorem product_low {x y : β} {a b c d m : Int} (ha : numbers.le (numbers.of a) x) (hb : numbers.le x (numbers.of b))
    (hc : numbers.le (numbers.of c) y) (hd : numbers.le y (numbers.of d)) (ac : m ≤ a * c) (ad : m ≤ a * d)
    (bc : m ≤ b * c) (bd : m ≤ b * d) : numbers.le (numbers.of m) (numbers.mul x y) := by
  rw [numbers.mul_comm x y]
  rcases numbers.total (numbers.of 0) y with h | h
  · refine numbers.trans (side_low numbers hc hd ac ad) ?_
    rw [numbers.mul_comm (numbers.of a) y]
    exact numbers.mul_le h ha
  · refine numbers.trans (side_low numbers hc hd bc bd) ?_
    rw [numbers.mul_comm (numbers.of b) y]
    exact numbers.mul_ge h hb

/-- `exact_bounds_product`: the greatest of the four products is at or above the product of the two values. -/
theorem product_high {x y : β} {a b c d m : Int} (ha : numbers.le (numbers.of a) x) (hb : numbers.le x (numbers.of b))
    (hc : numbers.le (numbers.of c) y) (hd : numbers.le y (numbers.of d)) (ac : a * c ≤ m) (ad : a * d ≤ m)
    (bc : b * c ≤ m) (bd : b * d ≤ m) : numbers.le (numbers.mul x y) (numbers.of m) := by
  rw [numbers.mul_comm x y]
  rcases numbers.total (numbers.of 0) y with h | h
  · refine numbers.trans ?_ (side_high numbers hc hd bc bd)
    rw [numbers.mul_comm (numbers.of b) y]
    exact numbers.mul_le h hb
  · refine numbers.trans ?_ (side_high numbers hc hd ac ad)
    rw [numbers.mul_comm (numbers.of a) y]
    exact numbers.mul_ge h ha

/-! ## The bounds at other bits

The value `x` is at the fewer bits, and the value at the more bits is `p` times `x` for a power of two `p`. -/

/-- `exact_bounds_at` at more bits: both bounds times `p` hold `p` times the value. -/
theorem more_low {x : β} {a p : Int} (positive : 0 < p) (h : numbers.le (numbers.of a) x) :
    numbers.le (numbers.of (p * a)) (numbers.mul (numbers.of p) x) := by
  rw [numbers.of_mul]
  exact numbers.mul_le (numbers.mono (Int.le_of_lt positive)) h

theorem more_high {x : β} {b p : Int} (positive : 0 < p) (h : numbers.le x (numbers.of b)) :
    numbers.le (numbers.mul (numbers.of p) x) (numbers.of (p * b)) := by
  rw [numbers.of_mul]
  exact numbers.mul_le (numbers.mono (Int.le_of_lt positive)) h

/-- `exact_bounds_at` at fewer bits: the floor of the lower bound over `p` is at or below the value. -/
theorem fewer_low {x : β} {lower floor p : Int} (positive : 0 < p) (is_floor : p * floor ≤ lower)
    (h : numbers.le (numbers.of lower) (numbers.mul (numbers.of p) x)) : numbers.le (numbers.of floor) x := by
  refine numbers.cancel positive (numbers.trans ?_ h)
  rw [← numbers.of_mul]
  exact numbers.mono is_floor

/-- `exact_bounds_at` at fewer bits: an integer whose product with `p` is at or above the upper bound is at or above the
value. The floor of the upper bound is such an integer where the division has no rest. The next integer is one where
it has a rest. -/
theorem fewer_high {x : β} {upper above p : Int} (positive : 0 < p) (is_above : upper ≤ p * above)
    (h : numbers.le (numbers.mul (numbers.of p) x) (numbers.of upper)) : numbers.le x (numbers.of above) := by
  refine numbers.cancel positive (numbers.trans h ?_)
  rw [← numbers.of_mul]
  exact numbers.mono is_above

/-! ## The logarithm to base 2

The digits of `bounds_log2_digits` for a value `x` at least 1 and below 2. The rest `m` starts at `x`. Each step squares
it, and a square at 2 or above gives the digit 1 and leaves its half. -/

/-- `Numbers` with the two rules of a product that the powers take. The real numbers are such values. -/
structure Powers (α : Type) extends Numbers α where
  mul_assoc : ∀ a b c : α, mul (mul a b) c = mul a (mul b c)
  mul_one : ∀ a : α, mul a (of 1) = a

/-- The integers are such values too. -/
def integer_powers : Powers Int where
  toNumbers := integers
  mul_assoc := Int.mul_assoc
  mul_one := Int.mul_one

variable {γ : Type} (powers : Powers γ)

/-- `x` to a whole power. -/
def power (x : γ) : Nat → γ
  | 0 => powers.of 1
  | k + 1 => powers.mul (power x k) x

theorem power_add (x : γ) (j k : Nat) :
    power powers x (j + k) = powers.mul (power powers x j) (power powers x k) := by
  induction k with
  | zero => exact (powers.mul_one _).symm
  | succ k ih =>
    show powers.mul (power powers x (j + k)) x = _
    rw [ih, powers.mul_assoc]
    rfl

/-- The steps of the loop from `x`: the count of the digits, the digits as one integer, and the rest. -/
inductive Digits (x : γ) : Nat → Nat → γ → Prop
  | start (one : powers.le (powers.of 1) x) (two : ¬ powers.le (powers.of 2) x) : Digits x 0 0 x
  | zero {n a : Nat} {m : γ} (before : Digits x n a m) (below : ¬ powers.le (powers.of 2) (powers.mul m m)) :
      Digits x (n + 1) (2 * a) (powers.mul m m)
  | one {n a : Nat} {m half : γ} (before : Digits x n a m) (above : powers.le (powers.of 2) (powers.mul m m))
      (is_half : powers.mul (powers.of 2) half = powers.mul m m) : Digits x (n + 1) (2 * a + 1) half

/-- The rest stays at least 1 and below 2. -/
theorem digits_rest {x m : γ} {n a : Nat} (h : Digits powers x n a m) :
    powers.le (powers.of 1) m ∧ ¬ powers.le (powers.of 2) m := by
  induction h with
  | start one two => exact ⟨one, two⟩
  | @zero n a m _ below ih =>
    refine ⟨?_, below⟩
    have nonneg : powers.le (powers.of 0) m := powers.trans (powers.mono (by decide)) ih.1
    have square := powers.mul_le nonneg ih.1
    rw [powers.mul_one] at square
    exact powers.trans ih.1 square
  | @one n a m half _ above is_half ih =>
    constructor
    · refine powers.cancel (p := 2) (by decide) ?_
      rw [powers.mul_one, is_half]
      exact above
    · intro high
      have nonneg : powers.le (powers.of 0) m := powers.trans (powers.mono (by decide)) ih.1
      have low : powers.le m (powers.of 2) := (powers.total m (powers.of 2)).resolve_right ih.2
      have four := powers.mul_le (powers.mono (show (0 : Int) ≤ 2 by decide)) high
      rw [is_half] at four
      have under := powers.mul_le nonneg low
      rw [powers.mul_comm m (powers.of 2)] at under
      exact ih.2 (powers.cancel (p := 2) (by decide) (powers.trans four under))

theorem two_power_double (a : Nat) : ((2 : Int) ^ (2 * a)) = 2 ^ a * 2 ^ a := by
  rw [Nat.two_mul, Int.pow_add]

/-- `x` to the power `2 ^ n` is 2 to the digits, times the rest. -/
theorem digits_power {x m : γ} {n a : Nat} (h : Digits powers x n a m) :
    power powers x (2 ^ n) = powers.mul (powers.of (2 ^ a)) m := by
  have square : ∀ {n a : Nat} {m : γ}, power powers x (2 ^ n) = powers.mul (powers.of (2 ^ a)) m →
      power powers x (2 ^ (n + 1)) = powers.mul (powers.of (2 ^ (2 * a))) (powers.mul m m) := by
    intro n a m before
    rw [Nat.pow_succ, Nat.mul_two, power_add, before, two_power_double, powers.of_mul, powers.mul_assoc,
      powers.mul_assoc, ← powers.mul_assoc m, powers.mul_comm m (powers.of (2 ^ a)), powers.mul_assoc]
  induction h with
  | start =>
    show powers.mul (powers.of 1) x = powers.mul (powers.of 1) x
    rfl
  | zero _ _ ih => exact square ih
  | one _ _ is_half ih =>
    rw [square ih, ← is_half, ← powers.mul_assoc, ← powers.of_mul, ← Int.pow_succ]

/-- `exact_bounds_log2` for a value at least 1 and below 2: `a` is the largest integer whose power of two is not above
`x ^ (2 ^ n)`. -/
theorem digits_bounds {x m : γ} {n a : Nat} (h : Digits powers x n a m) :
    powers.le (powers.of (2 ^ a)) (power powers x (2 ^ n)) ∧
      ¬ powers.le (powers.of (2 ^ (a + 1))) (power powers x (2 ^ n)) := by
  have positive : (0 : Int) < 2 ^ a := Int.pow_pos (by decide)
  obtain ⟨one, two⟩ := digits_rest powers h
  rw [digits_power powers h]
  constructor
  · have low := powers.mul_le (powers.mono (Int.le_of_lt positive)) one
    rw [powers.mul_one] at low
    exact low
  · intro high
    rw [Int.pow_succ, powers.of_mul] at high
    exact two (powers.cancel positive high)

/-- The C starts its digits at the whole power `k` in the fraction. After `n` steps they are `k * 2 ^ n` plus the digits
above. -/
theorem digits_start (k : Int) (n a digit : Nat) :
    2 * (k * 2 ^ n + (a : Int)) + digit = k * 2 ^ (n + 1) + ((2 * a + digit : Nat) : Int) := by
  rw [Int.pow_succ, ← Int.mul_assoc, Int.mul_comm (k * 2 ^ n) 2]
  omega

end ExactTypes.Bounds
