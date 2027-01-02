import Fparith.Types
import Fparith.Ways
import Fparith.Rows

/-!
# Any form to any form

Each form is a set of points of R: the number `n` of a form with `part` bits below its point is `n / 2 ^ part`. An
operation has one exact value in R, and a call asks for it in one form. `into` takes the value `n / d` to the form with
one round. Nothing in it names the forms that the value came from.

* `into_agree`: two exact values that are equal in R give one number in each form, for each round. The forms of their
  factors do not matter.
* `resize_any`, `product_any`, `sum_any`, `difference_any`, `brought_any`, `scaled_any`, `ratio_any`: each operation is
  `into` of its exact value, from any forms to any form.

Each form is a chart, and a call goes from chart to chart.

* `Chart`, `transition`, `lift`. The anchor of a point of this atlas is its number of R, and points with
  one anchor go to one point of each chart.
* `transition_exact`, `there_and_back`. Where two charts overlap, the transition between them is exact, both ways.
* `on_plane`, `off_plane`: a value whose round lies in the form gives that round. Each other value gives one end of the
  form.

A value off the plane has a phase, or no value in R.

* `root_phase`, `past_phase`: a value off the plane is a point of the plane with a phase. A root below 0 has a quarter
  turn, and a result past the form has its whole turns round the form.
* `off_ratio`, `off_quotient`: a division by 0 has no value in R, and one answer that does not depend on a round.

The table of the types has these laws.

* `rows_bits`, `rows_products`, `rows_names`, `rows_closed`: each form has the bits of its word, each product
  has the sums of the bits of its factors, and no form has two rows.
-/

namespace Fparith

/-- The exact value `n / d` in the form `to`, with one round. -/
def into (to : Form) (style : Style) (wraps : Bool) (n : Int) (d : Nat) : Int :=
  let round := quotientBy style (n * (2 ^ to.part : Nat)) d
  if wraps then wrapped round (to.whole + to.part) else saturated round (to.whole + to.part)

/-- A factor of both sides of a fraction does not change its round. -/
theorem quotientBy_factor (style : Style) (n : Int) (d k : Nat) (pos : 0 < k) :
    quotientBy style (n * k) (d * k) = quotientBy style n d := by
  have posi : (0 : Int) < (k : Int) := by exact_mod_cast pos
  have q : n * (k : Int) / ((d * k : Nat) : Int) = n / d := by
    rw [Int.natCast_mul]; exact Int.mul_ediv_mul_of_pos_left _ _ posi
  have r : n * (k : Int) % ((d * k : Nat) : Int) = n % d * k := by
    rw [Int.emod_def, q, Int.emod_def, Int.sub_mul, Int.natCast_mul, Int.mul_right_comm]
  have t : (n * (k : Int)).tdiv ((d * k : Nat) : Int) = n.tdiv d := by
    rw [Int.natCast_mul]; exact Int.mul_tdiv_mul_of_pos_left _ _ posi
  have scale : ∀ a b : Int, a * k > b * k ↔ a > b := fun a b => Int.mul_lt_mul_right posi
  have same : ∀ a b : Int, a * k = b * k ↔ a = b := fun a b => Int.mul_eq_mul_right_iff (by omega)
  have twice : 2 * (n % (d : Int) * (k : Int)) = 2 * (n % d) * k := by rw [Int.mul_assoc]
  cases style with
  | nearest =>
    simp only [quotientBy]
    rw [q, r, twice, Int.natCast_mul]
    simp only [scale, same]
  | down => exact q
  | zero => exact t
  | up =>
    simp only [quotientBy]
    rw [q, r]
    have some : n % (d : Int) * (k : Int) ≠ 0 ↔ n % (d : Int) ≠ 0 := by
      have z := same (n % d) 0
      rw [Int.zero_mul] at z
      exact not_congr z
    simp only [some]
  | halfUp =>
    simp only [quotientBy]
    rw [q, r, twice, Int.natCast_mul]
    have least : 2 * (n % (d : Int)) * (k : Int) ≥ (d : Int) * k ↔ 2 * (n % (d : Int)) ≥ d :=
      Int.mul_le_mul_right posi
    simp only [least]

/-- Any form to any form. Two exact values that are equal in R give one number in the form `to`. -/
theorem into_agree (to : Form) (style : Style) (wraps : Bool) (n m : Int) (d e : Nat) (hd : 0 < d) (he : 0 < e)
    (equal : n * e = m * d) : into to style wraps n d = into to style wraps m e := by
  have left := quotientBy_factor style (n * (2 ^ to.part : Nat)) d e he
  have right := quotientBy_factor style (m * (2 ^ to.part : Nat)) e d hd
  have numbers : n * ((2 ^ to.part : Nat) : Int) * (e : Int) = m * ((2 ^ to.part : Nat) : Int) * (d : Int) := by
    rw [Int.mul_right_comm, equal, Int.mul_right_comm]
  rw [numbers, Nat.mul_comm d e] at left
  unfold into
  simp only
  rw [← left, right]

/-- A `resize` from any form is `into` of the number of R that the form gives it. -/
theorem resize_any (n : Int) (part : Nat) (to : Form) (style : Style) (wraps : Bool) :
    resize n part to style wraps = into to style wraps n (2 ^ part) := by
  have round : roundBy style (n * (2 ^ (to.part - part) : Nat)) (part - to.part) =
      quotientBy style (n * (2 ^ to.part : Nat)) (2 ^ part) := by
    unfold roundBy
    by_cases finer : part ≤ to.part
    · have e1 : 2 ^ to.part = 2 ^ (to.part - part) * 2 ^ part := by
        rw [← Nat.pow_add, show to.part - part + part = to.part by omega]
      have f := quotientBy_factor style (n * (2 ^ (to.part - part) : Nat)) 1 (2 ^ part) (Nat.two_pow_pos _)
      rw [show part - to.part = 0 by omega, Nat.pow_zero, ← f, Nat.one_mul, e1, Int.natCast_mul, Int.mul_assoc]
    · have e1 : 2 ^ part = 2 ^ (part - to.part) * 2 ^ to.part := by
        rw [← Nat.pow_add, show part - to.part + to.part = part by omega]
      have f := quotientBy_factor style n (2 ^ (part - to.part)) (2 ^ to.part) (Nat.two_pow_pos _)
      rw [show to.part - part = 0 by omega, Nat.pow_zero, Int.natCast_one, Int.mul_one, ← f, ← e1]
  unfold resize into
  simp only
  rw [round]

/-- `fparith_product`, from any two forms to any form. -/
theorem product_any (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (ht : to.Right) (style : Style)
    (wraps : Bool) :
    fproduct x y fx fy to style wraps = into to style wraps (x * y) (2 ^ fx.part * 2 ^ fy.part) := by
  rw [fproduct_standard x y hx hy fx fy to ht, resize_any, Nat.pow_add]

/-- Two numbers of two forms on their common denominator. -/
theorem common (x y : Int) (a b : Nat) :
    (x * (2 ^ ((if a > b then a else b) - a) : Nat) + y * (2 ^ ((if a > b then a else b) - b) : Nat)) *
        ((2 ^ a * 2 ^ b : Nat) : Int) =
      (x * (2 ^ b : Nat) + y * (2 ^ a : Nat)) * ((2 ^ (if a > b then a else b) : Nat) : Int) := by
  have e1 : 2 ^ ((if a > b then a else b) - a) * 2 ^ a = 2 ^ (if a > b then a else b) := by
    rw [← Nat.pow_add]; congr 1; split <;> omega
  have e2 : 2 ^ ((if a > b then a else b) - b) * 2 ^ b = 2 ^ (if a > b then a else b) := by
    rw [← Nat.pow_add]; congr 1; split <;> omega
  have i1 : ((2 ^ ((if a > b then a else b) - a) : Nat) : Int) * ((2 ^ a : Nat) : Int) =
      ((2 ^ (if a > b then a else b) : Nat) : Int) := by rw [← Int.natCast_mul, e1]
  have i2 : ((2 ^ ((if a > b then a else b) - b) : Nat) : Int) * ((2 ^ b : Nat) : Int) =
      ((2 ^ (if a > b then a else b) : Nat) : Int) := by rw [← Int.natCast_mul, e2]
  rw [Int.natCast_mul, Int.add_mul, Int.add_mul]
  congr 1
  · rw [← i1, Int.mul_assoc, Int.mul_assoc]; congr 1; rw [← Int.mul_assoc, Int.mul_comm]
  · rw [← i2, Int.mul_assoc, Int.mul_assoc]; congr 1
    rw [Int.mul_comm ((2 ^ a : Nat) : Int) ((2 ^ b : Nat) : Int), ← Int.mul_assoc, Int.mul_comm]

/-- `fparith_sum`, from any two forms to any form. -/
theorem sum_any (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (hfx : fx.Right) (hfy : fy.Right)
    (ht : to.Right) (style : Style) (wraps : Bool) :
    fsum x y fx fy to style wraps =
      into to style wraps (x * (2 ^ fy.part : Nat) + y * (2 ^ fx.part : Nat)) (2 ^ fx.part * 2 ^ fy.part) := by
  rw [fsum_standard x y hx hy fx fy to hfx hfy ht, resize_any]
  exact into_agree _ _ _ _ _ _ _ (Nat.two_pow_pos _) (Nat.mul_pos (Nat.two_pow_pos _) (Nat.two_pow_pos _))
    (common x y fx.part fy.part)

/-- `fparith_difference`, from any two forms to any form. -/
theorem difference_any (x y : Int) (hx : Number x) (hy : Number y) (fx fy to : Form) (hfx : fx.Right) (hfy : fy.Right)
    (ht : to.Right) (style : Style) (wraps : Bool) :
    fdifference x y fx fy to style wraps =
      into to style wraps (x * (2 ^ fy.part : Nat) - y * (2 ^ fx.part : Nat)) (2 ^ fx.part * 2 ^ fy.part) := by
  rw [fdifference_standard x y hx hy fx fy to hfx hfy ht, resize_any]
  have c := common x (-y) fx.part fy.part
  rw [Int.neg_mul, Int.neg_mul, ← Int.sub_eq_add_neg, ← Int.sub_eq_add_neg] at c
  exact into_agree _ _ _ _ _ _ _ (Nat.two_pow_pos _) (Nat.mul_pos (Nat.two_pow_pos _) (Nat.two_pow_pos _)) c

/-- `fparith_brought`, from any form with the bits of `to` below its point. -/
theorem brought_any (n : Int) (part : Nat) (to : Form) (finer : to.part ≤ part) (style : Style) (wraps : Bool) :
    brought n part to style wraps = into to style wraps n (2 ^ part) := by
  rw [brought_standard n part to finer, resize_any]

/-- `kept` is `into` for whole numbers of 64 bits. -/
theorem kept_into (style : Style) (wraps : Bool) (n : Int) (d : Nat) :
    kept (quotientBy style n d) wraps = into ⟨64, 0⟩ style wraps n d := by
  unfold kept into
  simp only [Nat.pow_zero, Int.natCast_one, Int.mul_one, Nat.add_zero]

/-- `fparith_scaled`, where the caller knows the forms: the numbers alone, over `2 ^ shift`. -/
theorem scaled_any (x y : Int) (hx : Number x) (hy : Number y) (shift : Nat) (hs : shift ≤ 63) (style : Style)
    (wraps : Bool) : scaled x y shift style wraps = into ⟨64, 0⟩ style wraps (x * y) (2 ^ shift) := by
  rw [scaled_standard x y hx hy shift hs]
  exact kept_into _ _ _ _

/-- `fparith_ratio` by a number above 0. -/
theorem ratio_any (x y under : Int) (hx : Number x) (hy : Number y) (hu : Number under) (pos : 0 < under) (style : Style)
    (wraps : Bool) :
    exactDivided (exactProduct x y) under style wraps = into ⟨64, 0⟩ style wraps (x * y) under.natAbs := by
  rw [ratio_standard x y under hx hy hu (by omega)]
  unfold quotient
  rw [ite_eq_right (by omega)]
  exact kept_into _ _ _ _

/-- On the plane of the form, `into` is the round alone, and no end of the form comes into it. -/
theorem on_plane (to : Form) (ht : to.Right) (style : Style) (wraps : Bool) (n : Int) (d : Nat)
    (inside : InForm (quotientBy style (n * (2 ^ to.part : Nat)) d) (to.whole + to.part)) :
    into to style wraps n d = quotientBy style (n * (2 ^ to.part : Nat)) d := by
  obtain ⟨low, high⟩ := inside
  obtain ⟨_, two, _⟩ := ht
  unfold into
  simp only
  cases wraps
  · simp only [Bool.false_eq_true, ↓reduceIte]
    exact saturated_same _ _ low high
  · simp only [↓reduceIte]
    have top : to.whole + to.part - 1 + 1 = to.whole + to.part := by omega
    have same := wrapped_same _ (to.whole + to.part - 1) low high
    rw [top] at same
    exact same

/-- Off the plane of the form, the value gives the end of the form on its side. -/
theorem off_plane (to : Form) (style : Style) (n : Int) (d : Nat)
    (outside : ¬InForm (quotientBy style (n * (2 ^ to.part : Nat)) d) (to.whole + to.part)) :
    into to style false n d = (2 ^ (to.whole + to.part - 1) : Nat) - 1 ∨
      into to style false n d = -(2 ^ (to.whole + to.part - 1) : Nat) := by
  unfold InForm at outside
  unfold into saturated
  simp only [Bool.false_eq_true, ↓reduceIte]
  generalize quotientBy style (n * (2 ^ to.part : Nat)) d = q at *
  generalize ((2 ^ (to.whole + to.part - 1) : Nat) : Int) = m at *
  (repeat' split) <;> omega

/-- A ratio by 0 has no value in R. It gives the greatest number, for each round. -/
theorem off_ratio (x y : Int) (style : Style) (wraps : Bool) :
    exactDivided (exactProduct x y) 0 style wraps = 9223372036854775807 := rfl

/-- A quotient of the standard by 0 has no value in R. It is the greatest number of its own form, in the form `to`. -/
theorem off_quotient (x : Int) (hx : Number x) (fx fy to : Form) (hfx : fx.Right) (hfy : fy.Right) (ht : to.Right)
    (style : Style) (wraps : Bool) :
    fquotient x 0 fx fy to style wraps =
      into to style wraps ((2 ^ (fx.whole + fx.part + fy.whole + fy.part - 1) : Nat) - 1) (2 ^ (fx.part + fy.whole - 1)) := by
  rw [fquotient_standard x 0 hx ⟨by decide, by decide⟩ fx fy to hfx hfy ht, ← resize_any]
  rfl

/-- The quarter turns that `fparith_root` gives beside its number. -/
def rootQuarters (n : Int) : Nat := if n < 0 then 1 else 0

/-- The square of a number with `quarters` quarter turns: each quarter turn of a root is a half turn of its square. -/
def turnedSquare (s : Int) (quarters : Nat) : Int := if quarters % 2 = 1 then -s else s

/-- A root below 0 is the root of the magnitude with its phase. The square of that phase gives the value back. -/
theorem root_phase (n : Int) : turnedSquare n.natAbs (rootQuarters n) = n := by
  unfold turnedSquare rootQuarters
  by_cases h : n < 0
  · rw [ite_eq_left (by rw [ite_eq_left h])]; omega
  · rw [ite_eq_right (by rw [ite_eq_right h]; decide)]; omega

/-- A result past the form is a point of the form and a count of whole turns round it, which is its phase. -/
theorem past_phase (to : Form) (style : Style) (n : Int) (d : Nat) :
    ∃ turns : Int, quotientBy style (n * (2 ^ to.part : Nat)) d =
      into to style true n d + turns * (2 ^ (to.whole + to.part) : Nat) := by
  unfold into wrapped
  simp only [↓reduceIte]
  generalize quotientBy style (n * (2 ^ to.part : Nat)) d = q
  have parts := Int.mul_ediv_add_emod q ((2 ^ (to.whole + to.part) : Nat) : Int)
  rw [Int.mul_comm] at parts
  generalize ((2 ^ (to.whole + to.part) : Nat) : Int) = p at *
  split
  · exact ⟨q / p + 1, by rw [Int.add_mul, Int.one_mul]; omega⟩
  · exact ⟨q / p, by omega⟩

/-- A chart of R: a form, whose point `n` has the anchor `n / 2 ^ part`. -/
structure Chart where
  form : Form
  right : form.Right

/-- Two points of two charts have one anchor where their numbers of R are equal. -/
def Anchor (A B : Chart) (n m : Int) : Prop := n * (2 ^ B.form.part : Nat) = m * (2 ^ A.form.part : Nat)

/-- The transition from the chart `A` to the chart `B`, with the round `style`. It is `fparith_resized`. -/
def transition (A B : Chart) (style : Style) (wraps : Bool) (n : Int) : Int :=
  fresized n A.form B.form style wraps

theorem transition_into (A B : Chart) (style : Style) (wraps : Bool) (n : Int) (h : Number n) :
    transition A B style wraps n = into B.form style wraps n (2 ^ A.form.part) := by
  unfold transition
  rw [fresized_standard n h _ _ B.right, resize_any]

/-- Points of any two charts with one anchor go to one point of each third chart. -/
theorem lift (A B C : Chart) (style : Style) (wraps : Bool) (n m : Int) (hn : Number n) (hm : Number m)
    (same : Anchor A B n m) : transition A C style wraps n = transition B C style wraps m := by
  rw [transition_into _ _ _ _ _ hn, transition_into _ _ _ _ _ hm]
  exact into_agree _ _ _ _ _ _ _ (Nat.two_pow_pos _) (Nat.two_pow_pos _) same

/-- A whole number over 1 has one round. -/
theorem quotientBy_whole (style : Style) (m : Int) (k : Nat) :
    quotientBy style (m * (2 ^ k : Nat)) (2 ^ k) = m := by
  have f := quotientBy_factor style m 1 (2 ^ k) (Nat.two_pow_pos k)
  rw [Nat.one_mul] at f
  rw [f]
  cases style <;> simp [quotientBy, Int.emod_one]

/-- Where two charts overlap, the transition is exact: it gives the point with the same anchor, for each round. -/
theorem transition_exact (A B : Chart) (style : Style) (wraps : Bool) (n m : Int) (hn : Number n)
    (inside : InForm m (B.form.whole + B.form.part)) (same : Anchor A B n m) : transition A B style wraps n = m := by
  rw [transition_into _ _ _ _ _ hn,
    into_agree B.form style wraps n m (2 ^ A.form.part) (2 ^ B.form.part) (Nat.two_pow_pos _) (Nat.two_pow_pos _) same,
    on_plane B.form B.right, quotientBy_whole]
  rw [quotientBy_whole]
  exact inside

/-- A point of the overlap comes back from the other chart as it was. -/
theorem there_and_back (A B : Chart) (style back : Style) (wraps : Bool) (n m : Int) (hn : Number n) (hm : Number m)
    (insideA : InForm n (A.form.whole + A.form.part)) (insideB : InForm m (B.form.whole + B.form.part))
    (same : Anchor A B n m) : transition B A back wraps (transition A B style wraps n) = n := by
  rw [transition_exact A B style wraps n m hn insideB same]
  exact transition_exact B A back wraps m n hm insideA same.symm

/-- The row of a form in the table. -/
def rowOf (name : String) : Option FormRow := formRows.find? (fun r => r.name == name)

/-- Each form of the table has as many bits as its word. -/
theorem rows_bits : formRows.all (fun r => r.whole ≥ 1 && r.whole + r.part == r.bits &&
    [16, 32, 64].contains r.bits) = true := by decide

/-- No form has two rows. -/
theorem rows_names : (formRows.map (fun r => (r.whole, r.part))).Nodup ∧ (formRows.map (·.name)).Nodup := by decide

/-- The form of each product of the table adds the bits of its two factors, and it is a form of the table. -/
theorem rows_products : productRows.all (fun p =>
    match rowOf p.one, rowOf p.other, rowOf p.product with
    | some a, some b, some c => c.whole == a.whole + b.whole && c.part == a.part + b.part && a.bits == b.bits
    | _, _, _ => false) = true := by decide

/-- Each two common forms of one width have their product in the table. -/
theorem rows_closed : formRows.all (fun a => formRows.all (fun b =>
    !(a.common && b.common && a.bits == b.bits && a.bits != 64) ||
      productRows.any (fun p => (p.one == a.name && p.other == b.name) || (p.one == b.name && p.other == a.name)))) =
    true := by decide

end Fparith
