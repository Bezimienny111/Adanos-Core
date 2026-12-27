# SPDX-License-Identifier: MPL-2.0
import csv
import unittest

from compare_adanos import compare, functions, DEFAULT, REFERENCE


class FunctionMapTests(unittest.TestCase):
    def test_address_code_and_ambiguity(self):
        row = {'RVA': '0x10', 'SHA256': 'a'}
        self.assertEqual(compare(row, {(16, 'a')})[0], 'OK')
        self.assertEqual(compare(row, {(32, 'a')})[0], 'PRZENIESIONA')
        self.assertEqual(compare(row, {(16, 'b')})[0], 'ZMIANA KODU')
        self.assertEqual(compare(row, {(32, 'b')})[0], 'PRZENIESIONA, ZMIANA KODU')
        self.assertEqual(compare(row, {(16, '-')})[0], 'BEZ ZAKRESU')
        self.assertIsNone(compare(row, None)[1])
        self.assertIsNone(compare(row, {(16, 'a'), (32, 'a')})[1])

    @unittest.skipUnless(DEFAULT.is_file(), 'Brak lokalnej instalacji')
    def test_installed_reference(self):
        symbols = functions(DEFAULT.read_bytes())
        with REFERENCE.open(encoding='utf-8') as file:
            rows = list(csv.DictReader(file, delimiter='\t'))
        self.assertTrue(rows)
        for row in rows:
            with self.subTest(function=row['Funkcja']):
                self.assertEqual(symbols.get(row['COFF']), {(int(row['RVA'], 16), row['SHA256'])})


if __name__ == '__main__':
    unittest.main()
