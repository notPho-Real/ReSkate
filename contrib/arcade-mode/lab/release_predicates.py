"""Read-only native prerequisites; never action or acceptance authority."""
import math


def finite_vector(value):
    return (isinstance(value, (list, tuple)) and len(value) == 3
            and all(type(x) in (int, float) and math.isfinite(x) for x in value))


def approach_release_ready(row, now_ns, owner):
    # Retained AC01/P50 release predicate: rising curved original wheel contact.
    if row.get('owner') != owner or row.get('state') != 100 or not 0 <= now_ns-row['ns'] < 150000000:
        return False
    velocity = row.get('velocity')
    if not finite_vector(velocity) or velocity[1] <= 3:
        return False
    contacts = row.get('board_raw_contact', {})
    if contacts.get('repeated_bytes_stable') is not True:
        return False
    return any(c.get('body_index') in (0, 1, 2, 3) and finite_vector(c.get('normal'))
               and .1 <= c['normal'][1] <= .6 and .98 <= sum(v*v for v in c['normal']) <= 1.02
               for c in contacts.get('raw_contacts', []))


def level_out_ready(row, now_ns, owner, phase, origin):
    if phase not in ('ascent', 'descent'):
        raise ValueError('Unknown Level Out phase')
    if (not isinstance(origin, dict) or not approach_release_ready(origin, origin['ns'], owner)
            or row.get('owner') != owner or row.get('state') != 201
            or not origin['ns'] < row['ns'] <= now_ns or now_ns-row['ns'] >= 150000000):
        return False
    words, velocity = row.get('request_words'), row.get('velocity')
    if (not isinstance(words, (list, tuple)) or len(words) < 2
            or any(type(x) is not int for x in words[:2]) or words[1] & 0xc000
            or words[0] & 0x40 or not finite_vector(velocity)):
        return False
    # Apex is neither signed case. No guessed gravity, input receipt or HUD
    # phase substitutes for the independent current native vertical velocity.
    return velocity[1] > 0 if phase == 'ascent' else velocity[1] < 0
