# Math API

`Vector2`, `Vector3`, `Vector4`, `Matrix4`, `Color`.

## Vector2 and Vector3 Modules

**Construction:**
```js
let v2 = new Vector2(x, y);
let v3 = new Vector3(x, y, z);
```

**Properties:**

* `x`, `y` (and `z` on Vector3) - Vector components.

**Methods** (the argument is a vector of the same type):

* `norm()` - Get vector length/norm.
* `dot(vec)` - Calculate vector dot product.
* `cross(vec)` - Cross product. On Vector3 it returns a new Vector3; on Vector2 it returns a number, the 2D "perp dot" product `x1*y2 - y1*x2`.
* `distance(vec)` - Distance between the two vectors.
* `distance2(vec)` - Squared distance (no square root; cheaper for comparisons).
* `add(vec)`, `sub(vec)` - Return a new vector, the sum or difference.
* `mul(vec)`, `div(vec)` - Return a new vector, the component-wise product or division.
* `toString()` - Returns the components as text, for logging.

## Vector4 Module

**Construction:**
```js
let vec = new Vector4(x, y, z, w);
```
```js
let test = new Vector4(0.0, 0.0, 0.0, 1.0);
```

**Properties:**

* `x`, `y`, `z`, `w` - Vector components.

**Methods:**

* `norm()` - Get vector length/norm.
* `dot(vec2)` - Calculate vector dot product.
* `cross(vec2)` - Calculate vector cross product.
* `distance(vec2)` - Calculate vector distances.
* `distance2(vec2)` - Calculate vector squared distances.
* `add(vec2)` - Returns a new vector, the sum of this vector and `vec2`.
* `sub(vec2)` - Returns a new vector, the difference of this vector and `vec2`.
* `mul(vec2)` - Returns a new vector, the component-wise product of this vector and `vec2`.
* `div(vec2)` - Returns a new vector, the component-wise division of this vector by `vec2`.
* `equals(vec2)` - Returns true if every component matches `vec2`.
* `toString()` - Returns the components as text, for logging.

## Matrix4 Module

**Construction:**
```js
let mat = new Matrix4(m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15, m16)
```
or
```js
let mat = new Matrix4(); // No arguments means identity matrix.
```

**Properties:**

* `length` - 16.

**Methods:**

* `toArray()` - Returns an array from the matrix.
* `fromArray()` - Puts the first 16 numbers of the array as the matrix elements.
* `clone()` - Create a new clone of the given matrix.
* `copy(mat)` - Copy the matrix contents to the given matrix.
* `transpose()` - Transpose matrix.
* `invert()` - Calculate matrix inverse.
* `identity()` - Put matrix identity.
* `mul(mat)` - Returns a new matrix, the product of this matrix and `mat`.
* `equals(mat)` - Returns true if every element matches `mat`.
* `toString()` - Returns the 16 elements as text, for logging.

Matrix4 components can also be accessed as an array: `mat[n]` from 0 to 15.

## Color module

* `let col = Color.new(r, g, b, *a*)` - Returns a color object from the specified RGB(A) parameters.
* `let r = Color.getR(col)` - Get red intensity of the color.
* `let g = Color.getG(col)` - Get green intensity of the color.
* `let b = Color.getB(col)` - Get blue intensity of the color.
* `let a = Color.getA(col)` - Get alpha intensity of the color.
* `Color.setR(col, r)` - Set red intensity of the color.
* `Color.setG(col, g)` - Set green intensity of the color.
* `Color.setB(col, b)` - Set blue intensity of the color.
* `Color.setA(col, a)` - Set alpha intensity of the color.
