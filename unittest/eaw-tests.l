;;; -*- Mode: Lisp; Package: EDITOR; Encoding: utf-8 -*-
;;; EAW: 日本語の自然文に出る約物は CJK として 2 桁で数える。
;;;
;;; U+2014 (EM DASH)、U+2026 (HORIZONTAL ELLIPSIS)、U+2018/U+2019、
;;; U+201C/U+201D (引用符)、U+2020-U+2022 (dagger/bullet) 等は UAX #11 で
;;; Ambiguous。xyzzy 本文は CJK として Wide 扱い (src/core/eaw.h) なのに、
;;; src/core/eaw.cc の is_ambiguous が U+2010-U+215F を外していたため
;;; 1 桁で数え、日本語フォントの全角グリフを 1 セルに押し込めて
;;; 字間が不均等に見えていた。ターミナル側は Narrow のまま
;;; (src/core/term.cc が ambiguous_is_wide=0 で引く)。

(deftest eaw-general-punctuation-is-wide-in-editor ()
  "約物 (… — “” ‘’ † ‡ •) は本文では 2 桁。"
  (list (char-columns (code-char #x2026))  ; HORIZONTAL ELLIPSIS …
        (char-columns (code-char #x2014))  ; EM DASH —
        (char-columns (code-char #x201C))  ; LEFT DOUBLE QUOTATION MARK “
        (char-columns (code-char #x201D))  ; RIGHT DOUBLE QUOTATION MARK ”
        (char-columns (code-char #x2018))  ; LEFT SINGLE QUOTATION MARK ‘
        (char-columns (code-char #x2019))  ; RIGHT SINGLE QUOTATION MARK ’
        (char-columns (code-char #x2022))) ; BULLET •
  => (2 2 2 2 2 2 2))

(deftest eaw-dash-variants-are-wide-in-editor ()
  "ダーシ類 (‐ – ―) は本文では 2 桁。"
  (list (char-columns (code-char #x2010))  ; HYPHEN ‐
        (char-columns (code-char #x2013))  ; EN DASH –
        (char-columns (code-char #x2015))) ; HORIZONTAL BAR ―
  => (2 2 2))

(deftest eaw-emoji-presentation ()
  (list (count-column "⛄☃️❄️") (count-column "❄") (count-column "❄︎")
        (count-column "A❄️B") (count-column "❄️❄️") (count-column "😀"))
  => (6 1 1 4 4 2))

(deftest eaw-emoji-buffer-columns ()
  (with-temp-buffer
    (insert "A⛄☃️❄️B")
    (list (current-column) (progn (goto-column 7) (current-column))
          (- (point-max) (point))))
  => (8 7 1))

(deftest eaw-emoji-sequences ()
  (list (count-column "A👩‍💻🇯🇵B") (count-column "🇯🇵🇺🇸")
        (count-column "👨‍👩‍👧‍👦👍🏽1️⃣") (count-column "👩🏽‍💻"))
  => (6 4 6 2))

(deftest eaw-emoji-cursor ()
  (with-temp-buffer
    (insert "A👩‍💻🇯🇵B")
    (goto-char (1+ (point-min)))
    (let ((start (point)))
      (list (progn (forward-char) (- (point) start)) (current-column)
            (progn (forward-char) (- (point) start)) (current-column)
            (progn (backward-char) (- (point) start))
            (progn (backward-char) (- (point) start))
            (progn (goto-column 5) (- (point) start)))))
  => (3 3 5 5 3 0 5))

(defun check-emoji-delete (s offset command &optional (n 1))
  (with-temp-buffer
    (insert "A" s "B")
    (goto-char (+ (point-min) 1 offset))
    (undo-boundary)
    (funcall command n)
    (and (= (point) (1+ (point-min)))
         (equal (buffer-substring (point-min) (point-max)) "AB")
         (progn (undo)
                (equal (buffer-substring (point-min) (point-max)) (concat "A" s "B")))
         (progn (redo)
                (equal (buffer-substring (point-min) (point-max)) "AB")))))

(deftest eaw-emoji-delete-keys ()
  (every #'(lambda (s)
             (and (check-emoji-delete s 0 #'ed::delete-char-or-selection)
                  (check-emoji-delete s (length s) #'ed::delete-backward-char-or-selection)
                  (check-emoji-delete s (length s) #'ed::backward-delete-char-untabify-or-selection)))
         '("👩‍💻" "🇯🇵" "❄️" "1️⃣" "👍🏽" "👨‍👩‍👧‍👦"))
  => t)

(deftest eaw-emoji-delete-count ()
  (let ((s "🇯🇵🇺🇸👩🏽‍💻"))
    (and (check-emoji-delete s 0 #'delete-char 3)
         (check-emoji-delete s (length s) #'delete-backward-char 3)))
  => t)

(deftest eaw-emoji-delete-inside ()
  (and (check-emoji-delete "👩‍💻" 1 #'delete-char)
       (check-emoji-delete "👩‍💻" 2 #'delete-backward-char)
       (check-emoji-delete "🇯🇵" 1 #'delete-backward-char))
  => t)

(deftest eaw-emoji-delete-neighbours ()
  (with-temp-buffer
    (insert "A🇫🇷🇺🇸👩‍💻B")
    (goto-char (+ (point-min) 3))
    (delete-char)
    (let ((first (buffer-substring (point-min) (point-max))))
      (delete-backward-char)
      (list first (buffer-substring (point-min) (point-max)))))
  => ("A🇫🇷👩‍💻B" "A👩‍💻B"))

(deftest eaw-emoji-delete-limits ()
  (with-temp-buffer
    (insert "A👩‍💻B")
    (narrow-to-region 1 4)
    (goto-char (point-min))
    (delete-backward-char)
    (goto-char (point-max))
    (delete-char)
    (goto-char 2)
    (delete-char 0)
    (widen)
    (buffer-substring (point-min) (point-max)))
  => "A👩‍💻B")
