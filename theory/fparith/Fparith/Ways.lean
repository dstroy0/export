import Fparith.Root

/-!
# fparith, the ways and the triangle

- `flengthThree_standard`. The length of a way of three sides is the whole root of the exact sum of the squares.
- `funit`, `unit_standard`. Each side of a unit is the side of the grown way over its length, with one round.
- `grownBits_most`. A way grows while its longer side stays below `2 ^ 30`.
- `triangle_standard`. The foot of the corner comes from the exact sum of the squares, with one round.
- `between`. The turn that a way lies inside, from the signs of three exact cross products.
-/

namespace Fparith

/-- The magnitude of an exact number as three words. -/
def wideFrom (e : Exact) : Wide := ⟨e.low, e.high, 0⟩

/-- `exact_length`. -/
def lengthOf (e : Exact) : Nat := (rooted (wideFrom e) 96).root.value

/-- The length of an exact number at 0 or above is its whole root. -/
theorem lengthOf_standard (e : Exact) (he : e.Words) (h : 0 ≤ e.number) :
    ((lengthOf e : Int) * lengthOf e) ≤ e.number ∧ e.number < ((lengthOf e : Int) + 1) * ((lengthOf e : Int) + 1) := by
  have r := root_exact (wideFrom e) ⟨he.1, he.2, Nat.zero_lt_succ _⟩
  have size : (wideFrom e).value = e.size := by simp only [wideFrom, Wide.value, Exact.size]; omega
  have value : (e.size : Int) = e.number := by
    unfold Exact.number at h ⊢
    cases b : e.isBelow <;> simp only [b, signed, Bool.false_eq_true, ↓reduceIte] at h ⊢
    omega
  rw [size] at r
  unfold lengthOf
  rw [← value]
  exact ⟨by exact_mod_cast r.2.1, by exact_mod_cast r.2.2⟩

/-- `fparith_length_three`. -/
def flengthThree (x y z : Int) : Nat := lengthOf (dotThreeExact x y z x y z)

/-- A square is at 0 or above. -/
theorem square_nonneg (n : Int) : 0 ≤ n * n := by
  rcases Int.le_total 0 n with up | down
  · exact Int.mul_nonneg up up
  · exact Int.mul_nonneg_of_nonpos_of_nonpos down down

theorem flengthThree_standard (x y z : Int) (hx : Side x) (hy : Side y) (hz : Side z) :
    ((flengthThree x y z : Int) * flengthThree x y z) ≤ x * x + y * y + z * z ∧
      x * x + y * y + z * z < ((flengthThree x y z : Int) + 1) * ((flengthThree x y z : Int) + 1) := by
  obtain ⟨number, words⟩ := dotThreeExact_number x y z x y z hx hy hz hx hy hz
  have sx := square_nonneg x
  have sy := square_nonneg y
  have sz := square_nonneg z
  have h := lengthOf_standard _ words (by rw [number]; omega)
  rw [number] at h
  exact h

/-- One step of the growth of a way: `part` bits more where the longer side stays below `2 ^ 30`. -/
def grownStep (most up part : Nat) : Nat := if word (most * 2 ^ (up + part)) < 1073741824 then up + part else up

/-- The bits that `fparith_unit` grows a way by. -/
def grownBits (most : Nat) : Nat :=
  if most < 1073741824 then grownStep most (grownStep most (grownStep most (grownStep most (grownStep most 0 16) 8) 4) 2) 1
  else 0

/-- A step keeps the longer side below `2 ^ 30`. -/
theorem grownStep_most (most up part : Nat) (hm : most < 1073741824) (hu : up + part ≤ 31)
    (h : most * 2 ^ up < 1073741824) :
    most * 2 ^ (grownStep most up part) < 1073741824 ∧ grownStep most up part ≤ up + part := by
  have power : 2 ^ (up + part) ≤ 2 ^ 31 := Nat.pow_le_pow_right (by decide) hu
  have room := Nat.mul_le_mul (Nat.le_of_lt hm) power
  have same : word (most * 2 ^ (up + part)) = most * 2 ^ (up + part) := by
    unfold word; exact Nat.mod_eq_of_lt (by omega)
  unfold grownStep
  rw [same]
  split <;> omega

/-- The grown way of a short one stays below `2 ^ 30`, and it grows by 31 bits at most. -/
theorem grownBits_most (most : Nat) (hm : most < 1073741824) :
    most * 2 ^ grownBits most < 1073741824 ∧ grownBits most ≤ 31 := by
  have h0 : most * 2 ^ 0 < 1073741824 := by omega
  obtain ⟨h1, u1⟩ := grownStep_most most 0 16 hm (by omega) h0
  obtain ⟨h2, u2⟩ := grownStep_most most _ 8 hm (by omega) h1
  obtain ⟨h3, u3⟩ := grownStep_most most _ 4 hm (by omega) h2
  obtain ⟨h4, u4⟩ := grownStep_most most _ 2 hm (by omega) h3
  obtain ⟨h5, u5⟩ := grownStep_most most _ 1 hm (by omega) h4
  unfold grownBits
  rw [ite_eq_left hm]
  exact ⟨h5, by omega⟩

/-- A length and the two sides of a unit in 2.30. -/
structure Way where
  length : Int
  x : Int
  y : Int

/-- `fparith_unit`. -/
def funit (x y : Int) (style : Style) (wraps : Bool) : Way :=
  let up := grownBits (if x.natAbs > y.natAbs then x.natAbs else y.natAbs)
  let wideX := x * (2 ^ up : Nat)
  let wideY := y * (2 ^ up : Nat)
  let length : Int := flength wideX wideY
  ⟨length.tdiv (2 ^ up : Nat),
    if length ≠ 0 then exactDivided (exactProduct wideX 1073741824) length style wraps else 0,
    if length ≠ 0 then exactDivided (exactProduct wideY 1073741824) length style wraps else 0⟩

/-- The grown side stays inside `2 ^ 62`. -/
theorem grown_side (x : Int) (other : Nat) (hx : Side x) (most : Nat) (hm : most = if x.natAbs > other then x.natAbs else other) :
    Side (x * (2 ^ grownBits most : Nat)) := by
  obtain ⟨_, _⟩ := hx
  by_cases small : most < 1073741824
  · obtain ⟨below, _⟩ := grownBits_most most small
    have le : x.natAbs ≤ most := by rw [hm]; split <;> omega
    have b := Nat.lt_of_le_of_lt (Nat.mul_le_mul_right (2 ^ grownBits most) le) below
    have e : (x * (2 ^ grownBits most : Nat)).natAbs = x.natAbs * 2 ^ grownBits most := by
      rw [Int.natAbs_mul, Int.natAbs_natCast]
    exact ⟨by omega, by omega⟩
  · have none : grownBits most = 0 := by unfold grownBits; rw [ite_eq_right small]
    rw [none, Nat.pow_zero, Int.natCast_one, Int.mul_one]
    exact ⟨by omega, by omega⟩

/-- Each side of the unit is the side of the grown way over its whole length, with one round. The length is the whole
root of the exact sum of the squares of the grown way, by `flength_standard`. -/
theorem unit_standard (x y : Int) (hx : Side x) (hy : Side y) (style : Style) (wraps : Bool)
    (up : Nat) (hup : up = grownBits (if x.natAbs > y.natAbs then x.natAbs else y.natAbs))
    (some : flength (x * (2 ^ up : Nat)) (y * (2 ^ up : Nat)) ≠ 0) :
    (funit x y style wraps).x = kept (quotient style (x * (2 ^ up : Nat) * 1073741824)
        (flength (x * (2 ^ up : Nat)) (y * (2 ^ up : Nat)))) wraps ∧
      (funit x y style wraps).y = kept (quotient style (y * (2 ^ up : Nat) * 1073741824)
        (flength (x * (2 ^ up : Nat)) (y * (2 ^ up : Nat)))) wraps := by
  have sx : Side (x * (2 ^ up : Nat)) := by rw [hup]; exact grown_side x y.natAbs hx _ rfl
  have sy : Side (y * (2 ^ up : Nat)) := by
    rw [hup]; exact grown_side y x.natAbs hy _ (by split <;> split <;> omega)
  have bound := (flength_standard _ _ sx sy).1
  have length : Number (flength (x * (2 ^ up : Nat)) (y * (2 ^ up : Nat)) : Int) := by
    refine ⟨by omega, ?_⟩
    have px : x * (2 ^ up : Nat) * (x * (2 ^ up : Nat)) ≤ 4611686018427387904 * 4611686018427387904 := by
      rw [← Int.natAbs_mul_self' (x * (2 ^ up : Nat))]
      have := product_size (x * (2 ^ up : Nat)) (x * (2 ^ up : Nat)) 4611686018427387904 4611686018427387904
        (by obtain ⟨_, _⟩ := sx; omega) (by obtain ⟨_, _⟩ := sx; omega)
      omega
    have py : y * (2 ^ up : Nat) * (y * (2 ^ up : Nat)) ≤ 4611686018427387904 * 4611686018427387904 := by
      rw [← Int.natAbs_mul_self' (y * (2 ^ up : Nat))]
      have := product_size (y * (2 ^ up : Nat)) (y * (2 ^ up : Nat)) 4611686018427387904 4611686018427387904
        (by obtain ⟨_, _⟩ := sy; omega) (by obtain ⟨_, _⟩ := sy; omega)
      omega
    generalize flength (x * (2 ^ up : Nat)) (y * (2 ^ up : Nat)) = l at *
    by_cases past : (l : Int) ≤ 9223372036854775807
    · exact past
    · have big : (9223372036854775808 : Int) ≤ l := by omega
      have := Int.mul_le_mul big big (by decide) (by omega)
      omega
  have one : Number 1073741824 := ⟨by decide, by decide⟩
  have nonzero : (flength (x * (2 ^ up : Nat)) (y * (2 ^ up : Nat)) : Int) ≠ 0 := by exact_mod_cast some
  unfold funit
  simp only [← hup]
  rw [ite_eq_left nonzero, ite_eq_left nonzero]
  exact ⟨ratio_standard _ _ _ sx.number one length nonzero _ _, ratio_standard _ _ _ sy.number one length nonzero _ _⟩

/-- `fparith_triangle`: the foot of the corner along the side `far`, and its height. -/
def triangle (one other far : Int) (style : Style) (wraps : Bool) : Int × Int :=
  let sum := exactSum (exactSum (exactProduct one one) (exactProduct far far)) (exactMinus (exactProduct other other))
  let foot := if far ≠ 0 then exactDivided sum (2 * far) style wraps else 0
  let rise := exactSum (exactProduct one one) (exactMinus (exactProduct foot foot))
  (foot, if exactSign rise > 0 then lengthOf rise else 0)

/-- The foot is `(one² + far² - other²) / (2 far)` with one round. The height is the whole root of `one² - foot²`, and 0
where that is not above 0. -/
theorem triangle_standard (one other far : Int) (h1 : 0 ≤ one ∧ one ≤ 2305843009213693952)
    (h2 : 0 ≤ other ∧ other ≤ 2305843009213693952) (h3 : 0 < far ∧ far ≤ 2305843009213693952) (style : Style)
    (wraps : Bool) :
    (triangle one other far style wraps).1 = kept (quotient style (one * one + far * far - other * other) (2 * far)) wraps ∧
      let foot := (triangle one other far style wraps).1
      let height := (triangle one other far style wraps).2
      if 0 < one * one - foot * foot then
        height * height ≤ one * one - foot * foot ∧ one * one - foot * foot < (height + 1) * (height + 1)
      else height = 0 := by
  have n1 : Number one := ⟨by omega, by omega⟩
  have n2 : Number other := ⟨by omega, by omega⟩
  have n3 : Number far := ⟨by omega, by omega⟩
  obtain ⟨p1, w1, s1⟩ := exactProduct_number one one n1 n1
  obtain ⟨p2, w2, s2⟩ := exactProduct_number other other n2 n2
  obtain ⟨p3, w3, s3⟩ := exactProduct_number far far n3 n3
  have b1 := product_size one one 2305843009213693952 2305843009213693952 (by omega) (by omega)
  have b2 := product_size other other 2305843009213693952 2305843009213693952 (by omega) (by omega)
  have b3 := product_size far far 2305843009213693952 2305843009213693952 (by omega) (by omega)
  obtain ⟨q1, v1, t1⟩ := exactSum_number _ _ w1 w3 (by rw [s1, s3]; omega)
  have m2 : (exactMinus (exactProduct other other)).size = other.natAbs * other.natAbs := s2
  obtain ⟨q2, v2, _⟩ := exactSum_number _ (exactMinus (exactProduct other other)) v1 w2 (by rw [m2]; omega)
  rw [q1, p1, p3, exactMinus_number, p2] at q2
  have foot : (triangle one other far style wraps).1 =
      kept (quotient style (one * one + far * far - other * other) (2 * far)) wraps := by
    unfold triangle
    simp only
    rw [ite_eq_left (by omega), exactDivided_value _ v2 _ ⟨by omega, by omega⟩ (by omega), q2, Int.sub_eq_add_neg]
  refine ⟨foot, ?_⟩
  have nf : Number (triangle one other far style wraps).1 := by rw [foot]; exact kept_number _ _
  have height : (triangle one other far style wraps).2 =
      if exactSign (exactSum (exactProduct one one) (exactMinus (exactProduct (triangle one other far style wraps).1
        (triangle one other far style wraps).1))) > 0 then
        (lengthOf (exactSum (exactProduct one one) (exactMinus (exactProduct (triangle one other far style wraps).1
          (triangle one other far style wraps).1))) : Int) else 0 := rfl
  simp only
  rw [height]
  generalize (triangle one other far style wraps).1 = f at *
  obtain ⟨p4, w4, s4⟩ := exactProduct_number f f nf nf
  have b4 := product_size f f 9223372036854775808 9223372036854775808 (by obtain ⟨_, _⟩ := nf; omega)
    (by obtain ⟨_, _⟩ := nf; omega)
  have m4 : (exactMinus (exactProduct f f)).size = f.natAbs * f.natAbs := s4
  obtain ⟨q5, v5, _⟩ := exactSum_number _ (exactMinus (exactProduct f f)) w1 w4 (by rw [s1, m4]; omega)
  rw [p1, exactMinus_number, p4, ← Int.sub_eq_add_neg] at q5
  have sign : exactSign (exactSum (exactProduct one one) (exactMinus (exactProduct f f))) > 0 ↔ 0 < one * one - f * f := by
    rw [← q5]
    generalize exactSum (exactProduct one one) (exactMinus (exactProduct f f)) = e
    unfold exactSign Exact.number Exact.size signed
    cases e.isBelow <;> simp only [Bool.false_eq_true, ↓reduceIte] <;> (repeat' split) <;> omega
  by_cases up : 0 < one * one - f * f
  · rw [ite_eq_left up, ite_eq_left (sign.mpr up)]
    have l := lengthOf_standard _ v5 (by rw [q5]; omega)
    rw [q5] at l
    exact l
  · rw [ite_eq_right up, ite_eq_right (fun s => up (sign.mp s))]

/-- `fparith_between`. Each order is exact by `order_standard`, and each sum by `dotExact_number`. -/
def between (fromX fromY toX toY x y : Int) : Bool :=
  let turn := order fromX toY fromY toX
  let past := order fromX y fromY x
  let left := order x toY y toX
  if turn = 0 ∧ exactSign (dotExact fromX fromY toX toY) > 0 then
    decide (past ≠ 0 ∨ exactSign (dotExact fromX fromY x y) < 0)
  else if turn ≥ 0 then decide (past > 0 ∧ left > 0) else decide (past > 0 ∨ left > 0)

end Fparith
