module Language.Stdlib.String.Strcmp (strcmp, strcmpUtf8) where

import Data.Text (Text)
import qualified Data.Text as T

strcmp :: Text -> Text -> IO Ordering
strcmp a b = pure (strcmpUtf8 (T.unpack a) (T.unpack b))

-- Compare NUL-terminated strings. UTF-8 byte order preserves Unicode scalar order.
strcmpUtf8 :: String -> String -> Ordering
strcmpUtf8 left right =
    compare (takeWhile (/= '\0') left) (takeWhile (/= '\0') right)