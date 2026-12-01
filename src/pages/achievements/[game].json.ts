// Static JSON achievement lists served at /achievements/<game>.json so /profile/, /players/<name>/,
// and the Worker validate and display achievements as pure data without executing game JavaScript.
import type { APIRoute } from 'astro';
import { achievementGames, achievementsOf } from '../../lib/dreamports';

export function getStaticPaths() {
  return achievementGames().map((game) => ({ params: { game } }));
}

export const GET: APIRoute = ({ params }) => {
  const list = achievementsOf(params.game!).map(({ id, title, description }) => ({ id, title, description }));
  return new Response(JSON.stringify(list), {
    headers: { 'Content-Type': 'application/json; charset=utf-8' },
  });
};
