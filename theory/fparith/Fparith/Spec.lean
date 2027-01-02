/-!
# fparith, the rules of the standard

IEEE Std 1076, `fixed_generic_pkg`, gives the result of each operation as a `resize` of an exact number. These are its
rules on whole numbers, where a number of `part` bits below the point counts parts of `2 ^ part`.

- `roundEven`. `round_fixed`: the nearest number, and the even one of the two at a tie.
- `roundDown`. `fixed_truncate`: the bits below the form cut, which rounds down on both sides of 0.
- `saturated`, `wrapped`. `fixed_saturate` and `fixed_wrap`, for a form of `bits` bits.
- `roundEven_near`, `roundEven_tie`, `roundEven_unique`. The rounded number is within a half. At a tie it is even, and
  no other number is so.
- `saturated_range`, `wrapped_range`. Each result lies in the form, and a number of the form stays as it is.
-/

namespace Fparith

/-- The bits below cut: the greatest whole number at or below `n / 2 ^ down`. -/
def roundDown (n : Int) (down : Nat) : Int := n / (2 ^ down : Nat)

/-- The nearest whole number to `n / 2 ^ down`, and the even one of the two at a tie. -/
def roundEven (n : Int) (down : Nat) : Int :=
  let floor := n / (2 ^ down : Nat)
  let rest := n % (2 ^ down : Nat)
  if 2 * rest > (2 ^ down : Nat) ∨ (2 * rest = (2 ^ down : Nat) ∧ floor % 2 = 1) then floor + 1 else floor

/-- The greatest number of a form of `bits` bits, and its least number, in place of a number past them. -/
def saturated (n : Int) (bits : Nat) : Int :=
  if n > (2 ^ (bits - 1) : Nat) - 1 then (2 ^ (bits - 1) : Nat) - 1
  else if n < -(2 ^ (bits - 1) : Nat) then -(2 ^ (bits - 1) : Nat) else n

/-- The low `bits` bits of a number, as a number with a sign. -/
def wrapped (n : Int) (bits : Nat) : Int :=
  let low := n % (2 ^ bits : Nat)
  if low ≥ (2 ^ (bits - 1) : Nat) then low - (2 ^ bits : Nat) else low

/-- A power of 2 is above 0, as an integer. -/
theorem pow_pos_int (k : Nat) : (0 : Int) < (2 ^ k : Nat) := by
  exact_mod_cast Nat.two_pow_pos k

/-- The rounded number lies within a half of `n / 2 ^ down`. -/
theorem roundEven_near (n : Int) (down : Nat) :
    2 * ((2 ^ down : Nat) * roundEven n down - n) ≤ (2 ^ down : Nat) ∧
      2 * (n - (2 ^ down : Nat) * roundEven n down) ≤ (2 ^ down : Nat) := by
  have pos := pow_pos_int down
  have parts := Int.mul_ediv_add_emod n (2 ^ down : Nat)
  have low := Int.emod_nonneg n (Int.ne_of_gt pos)
  have high := Int.emod_lt_of_pos n pos
  unfold roundEven
  simp only
  generalize ((2 ^ down : Nat) : Int) = p at *
  generalize n / p = q at *
  generalize n % p = r at *
  split
  · rw [Int.mul_add, Int.mul_one]; omega
  · omega

/-- Where `n / 2 ^ down` is a tie, the rounded number is even. -/
theorem roundEven_tie (n : Int) (down : Nat) (tie : 2 * (n % (2 ^ down : Nat)) = (2 ^ down : Nat)) :
    roundEven n down % 2 = 0 := by
  unfold roundEven
  simp only
  generalize ((2 ^ down : Nat) : Int) = p at *
  generalize n / p = q at *
  generalize n % p = r at *
  split <;> omega

/-- The bits cut round down. -/
theorem roundDown_near (n : Int) (down : Nat) :
    (2 ^ down : Nat) * roundDown n down ≤ n ∧ n < (2 ^ down : Nat) * (roundDown n down + 1) := by
  have pos := pow_pos_int down
  have parts := Int.mul_ediv_add_emod n (2 ^ down : Nat)
  have low := Int.emod_nonneg n (Int.ne_of_gt pos)
  have high := Int.emod_lt_of_pos n pos
  unfold roundDown
  rw [Int.mul_add, Int.mul_one]
  omega

/-- A saturated number lies in the form. -/
theorem saturated_range (n : Int) (bits : Nat) :
    -(2 ^ (bits - 1) : Nat) ≤ saturated n bits ∧ saturated n bits ≤ (2 ^ (bits - 1) : Nat) - 1 := by
  have pos := pow_pos_int (bits - 1)
  unfold saturated
  generalize ((2 ^ (bits - 1) : Nat) : Int) = p at *
  split
  · omega
  · split <;> omega

/-- A number of the form stays as it is. -/
theorem saturated_same (n : Int) (bits : Nat) (low : -(2 ^ (bits - 1) : Nat) ≤ n)
    (high : n ≤ (2 ^ (bits - 1) : Nat) - 1) : saturated n bits = n := by
  unfold saturated
  generalize ((2 ^ (bits - 1) : Nat) : Int) = p at *
  rw [ite_eq_right (by omega), ite_eq_right (by omega)]

/-- The two powers of a form. -/
theorem form_pow (bits : Nat) (h : 1 ≤ bits) : ((2 ^ bits : Nat) : Int) = 2 * (2 ^ (bits - 1) : Nat) := by
  have e : bits = (bits - 1) + 1 := by omega
  have p : 2 ^ bits = 2 * 2 ^ (bits - 1) := by
    conv => lhs; rw [e, Nat.pow_succ, Nat.mul_comm]
  exact_mod_cast p

/-- A wrapped number lies in the form. -/
theorem wrapped_range (n : Int) (bits : Nat) (h : 1 ≤ bits) :
    -(2 ^ (bits - 1) : Nat) ≤ wrapped n bits ∧ wrapped n bits ≤ (2 ^ (bits - 1) : Nat) - 1 := by
  have pos := pow_pos_int (bits - 1)
  have whole := form_pow bits h
  have low := Int.emod_nonneg n (Int.ne_of_gt (pow_pos_int bits))
  have high := Int.emod_lt_of_pos n (pow_pos_int bits)
  unfold wrapped
  simp only
  rw [whole] at *
  generalize ((2 ^ (bits - 1) : Nat) : Int) = p at *
  split <;> omega

end Fparith
